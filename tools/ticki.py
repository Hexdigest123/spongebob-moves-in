"""Prepare the local Music Grove stream from the supplied music-only cut.

Usage: python tools/ticki.py /path/to/nIzVLmjDs0A.m4a
Requires FFmpeg. The source recording is not needed to run the game.
"""
import subprocess
import sys
from pathlib import Path


if __name__ == "__main__":
    if len(sys.argv) != 2 or not Path(sys.argv[1]).is_file():
        raise SystemExit(__doc__)
    # This cut starts 99.887 seconds into the scene. The requested 1:40
    # cue falls at +113 ms; loop after the last sung response, before the outro.
    output = Path(__file__).resolve().parents[1] / "assets/desktop/ticki.ogg"
    subprocess.run([
        "ffmpeg", "-v", "error", "-y", "-i", sys.argv[1], "-vn", "-map_metadata", "-1",
        "-af", "atrim=start=0.113:duration=96,asetpts=PTS-STARTPTS,volume=3dB,"
               "afade=t=in:d=0.035,afade=t=out:st=95.7:d=0.3",
        "-ar", "48000", "-ac", "2", "-c:a", "libvorbis", "-q:a", "5", str(output)
    ], check=True)
