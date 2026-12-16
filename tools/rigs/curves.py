"""Sample local transforms from the supplied Unity 4 legacy AnimationClip JSON."""

import math
import struct
from operator import itemgetter

import numpy as np


_CHANNELS = (
    ("m_PositionCurves", "p"),
    ("m_RotationCurves", "q"),
    ("m_ScaleCurves", "s"),
)


def _unpack(vector):
    """Unity PackedIntVector, least-significant bits first, no item padding."""
    width = vector["m_BitSize"]
    mask = (1 << width) - 1
    data = int.from_bytes(bytes(vector["m_Data"]), "little")
    return np.fromiter(
        ((data >> (i * width)) & mask for i in range(vector["m_NumItems"])),
        dtype=np.int64,
    )


def _rotation_times(track):
    # Packed times are deltas in hundredths of a second, not frame indices.
    return _unpack(track["m_Times"]).cumsum() / 100.0


def _quaternions(vector):
    """Decode Unity PackedQuatVector (see AssetStudio AnimationClip.UnpackQuats)."""
    count = vector["m_NumItems"]
    result = np.empty((count, 4))
    for row, (word,) in zip(result, struct.iter_unpack("<I", bytes(vector["m_Data"])), strict=True):
        omitted = word & 3
        sign = -1 if word & 4 else 1
        word >>= 3
        square = 0.0
        # Components are written in xyzw order. The component immediately
        # after the omitted one (cyclically) has one less bit of precision.
        for axis in range(4):
            if axis == omitted:
                continue
            width = 9 if axis == (omitted + 1) % 4 else 10
            mask = (1 << width) - 1
            value = (word & mask) * 2.0 / mask - 1.0
            row[axis] = value
            square += value * value
            word >>= width
        row[omitted] = sign * math.sqrt(max(0.0, 1.0 - square))
    return result


def _interpolate(times, knots, values, incoming, outgoing):
    """Clamped cubic Hermite interpolation; slopes are derivatives per second."""
    rotation = values.shape[1] == 4
    if rotation:
        # q and -q represent the same pose. Flip derivatives with their key.
        dots = np.sum(values[1:] * values[:-1], axis=1)
        signs = np.cumprod(np.r_[1, np.where(dots < 0, -1, 1)])[:, None]
        values = values * signs
        incoming = incoming * signs
        outgoing = outgoing * signs

    left = np.searchsorted(knots, times, side="right") - 1
    right = np.minimum(left + 1, len(knots) - 1)
    left = np.maximum(left, 0)
    span = knots[right] - knots[left]
    u = np.divide(times - knots[left], span, out=np.zeros_like(span), where=span > 0)[:, None]
    a, b = values[left], values[right]
    m, n = outgoing[left], incoming[right]
    # An infinite tangent means hold the left value up to the exact next key.
    step = ~np.isfinite(m) | ~np.isfinite(n)
    if rotation:
        step = step.any(axis=1, keepdims=True)
    tangent = (1 - u) * np.where(step, 0, m) - u * np.where(step, 0, n)
    result = a + u * u * (3 - 2 * u) * (b - a) + span[:, None] * u * (1 - u) * tangent
    result = np.where(step, a, result)
    if rotation:
        length = np.linalg.norm(result, axis=1, keepdims=True)
        result[length[:, 0] == 0] = (0, 0, 0, 1)
        result /= np.where(length == 0, 1, length)
    return result


def duration(clip) -> float:
    """Last transform key in seconds, or zero for an empty clip."""
    end = 0.0
    for field, _ in _CHANNELS:
        for track in clip.get(field, ()):
            keys = track["curve"]["m_Curve"]
            if keys:
                end = max(end, keys[-1]["time"])
    for track in clip.get("m_CompressedRotationCurves", ()):
        knots = _rotation_times(track)
        if knots.size:
            end = max(end, knots[-1])
    return float(end)


def sample(clip, times) -> dict:
    """Return {leaf: {p, q, s}} arrays at seconds `times`; omit absent channels.

    Each row is xyz or xyzw (unit quaternion). Callers handle clip looping.
    """
    times = np.asarray(times, dtype=float)
    result = {}
    for field, channel in _CHANNELS:
        components = itemgetter(*("xyzw" if channel == "q" else "xyz"))
        for track in clip.get(field, ()):
            keys = track["curve"]["m_Curve"]
            if not keys:
                continue
            knots = np.array([key["time"] for key in keys], dtype=float)
            values, incoming, outgoing = (
                np.array([components(key[name]) for key in keys], dtype=float)
                for name in ("value", "inSlope", "outSlope")
            )
            leaf = track["path"].rsplit("/", 1)[-1]
            result.setdefault(leaf, {})[channel] = _interpolate(
                times, knots, values, incoming, outgoing
            )

    for track in clip.get("m_CompressedRotationCurves", ()):
        knots = _rotation_times(track)
        if not knots.size:
            continue
        values = _quaternions(track["m_Values"])
        # The packed curve stores one shared incoming/outgoing tangent per key.
        vector = track["m_Slopes"]
        levels = (1 << vector["m_BitSize"]) - 1
        slopes = vector["m_Start"] + _unpack(vector).reshape(-1, 4) * (
            vector["m_Range"] / max(1, levels)
        )
        leaf = track["m_Path"].rsplit("/", 1)[-1]
        result.setdefault(leaf, {})["q"] = _interpolate(times, knots, values, slopes, slopes)
    return result
