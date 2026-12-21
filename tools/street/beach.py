"""Right-facing beach regulars. All contours and costume seams are in cell space."""
from design import Fish, line, oval, path, transform, turn, tint


def _cel(contour, fill, ink, inset='', width=2.2):
    """Keep the ink continuous over the ends of the shadow and highlight shapes."""
    return path(contour, fill) + inset + line(contour, ink, width)


def _suzy(ginger=False):
    # 7 and 7A have the same silhouette, including the curled fringe and turned hem.
    if ginger:
        skin, ink, shadow, rays = '#b7d96a', '#354323', '#85ac4c', '#d2ea86'
        dress, seam, fold = '#aa78d6', '#46255c', '#8256ad'
        hair, edge, curl, band = '#ffb232', '#904017', '#e97918', '#956dca'
    else:
        skin, ink, shadow, rays = '#738ea4', '#21344b', '#4b6884', '#a8bed1'
        dress, seam, fold = '#f9e94e', '#66501b', '#d5b533'
        hair, edge, curl, band = '#fffefa', '#21768a', '#bdebf0', '#f9dd43'

    dorsal = _cel(
        'M53 38 Q38 37 32 45 L35 47 Q25 51 24 57 L27 58 Q20 63 20 68 '
        'L23 69 C15 80 20 99 30 105 L46 68 Z', rays, ink,
        path('M47 41 Q30 61 24 85 L29 102 L47 70 Z', skin)
        + line('M34 47 L42 47 M26 58 L37 57 M22 69 L32 67 M21 80 L29 78 '
               'M22 91 L30 88', shadow, 1.6))
    face = _cel(
        'M34 63 C40 47 53 24 67 24 Q80 24 84 41 '
        'C86 47 94 54 88 58 Q85 61 76 58 Q72 62 72 67 '
        'C79 68 75 74 68 75 L62 85 L30 76 Z', skin, ink,
        path('M34 63 L47 39 Q55 47 60 41 Q58 54 49 53 Q44 67 61 78 '
             'L47 77 L32 69 Z M62 69 Q68 72 75 69 Q75 76 66 75 Z', shadow)
        + line('M86 51 Q88 53 87 55', tint(skin, .6), 1.8))
    blouse = _cel(
        'M35 61 Q47 78 67 79 Q64 83 68 88 C72 94 68 97 64 97 '
        'Q60 101 61 111 Q46 119 27 111 Q24 87 35 61 Z', dress, seam,
        path('M35 62 Q23 110 61 107 L61 112 Q47 119 27 112 Q24 85 35 62 Z '
             'M53 95 Q60 98 62 92 Q61 102 53 95', fold)
        + line('M51 95 Q58 99 61 93', seam, 1.6)
        + line('M65 87 Q69 92 66 94 M59 101 L58 106', tint(dress, .68), 1.8))
    skirt = _cel(
        'M27 109 Q43 116 61 110 Q63 119 69 124 Q64 122 62 127 '
        'C60 131 55 124 50 128 Q45 133 40 129 Q36 126 32 129 '
        'C27 132 26 123 19 126 Q22 117 27 109 Z', dress, seam,
        path('M27 109 Q37 114 44 113 Q31 115 30 128 L25 125 L19 126 Z '
             'M41 128 L44 122 L45 130 Z M59 120 L63 126 L59 128 Z', fold)
        + line('M35 116 Q48 121 60 112', seam, 1.6)
        + line('M57 116 L60 121', tint(dress, .7), 2))
    coif = _cel(
        'M58 10 C68 4 80 9 81 22 Q74 17 64 26 C57 34 58 47 67 43 '
        'C62 54 48 52 46 39 C43 28 48 16 58 10 Z', hair, edge,
        path('M47 28 C44 44 57 53 61 42 Q56 34 65 23 Q54 30 56 41 Q49 40 47 28 Z '
             'M57 11 Q64 7 70 14 Q63 11 57 11 Z', curl)
        + line('M53 20 Q57 16 61 16 M76 19 Q70 14 67 15', tint(hair, -.18), 1.6))
    ribbon = _cel('M58 34 C56 24 71 14 80 21 L80 25 Q66 24 62 35 Z',
                  band, ink, line('M60 30 Q62 24 67 23', '#fff4af', 1.3), 1.8)
    fringe = _cel(
        'M61 35 C62 16 89 17 91 37 Q79 32 61 35 Z', hair, edge,
        path('M61 35 Q64 23 75 22 Q69 26 69 34 Z', curl)
        + line('M79 25 Q85 27 86 31', tint(curl, .6), 2), 2)
    return Fish(
        '7A' if ginger else '7', skin, ink, face + blouse + skirt + coif + ribbon + fringe,
        eyes=((83, 43, 5, 6.4), (71, 43, 6.5, 7.6)), mouth=(65, 60, 9.5),
        near=(40, 84), far=(58, 86), hips=(45, 122, 8), back=dorsal,
        expression='open', lashes=True, pupil=.44, fin='paddle', length=26,
        sleeve=dress, leg_width=6.5, knee=5, step=.93)


def _eight():
    skin, ink = '#ffb7a9', '#58232b'
    teal, seam = '#06bbc1', '#123748'
    face = _cel(
        'M25 67 C27 38 47 24 64 17 Q79 11 88 19 Q95 23 94 33 '
        'Q94 39 88 41 C84 48 80 61 70 68 L59 77 L28 71 Z', skin, ink,
        path('M27 59 Q29 31 65 17 L71 20 Q49 28 43 50 L38 63 Z', '#e28388')
        + path('M37 45 Q44 35 58 29 Q47 47 60 54 Q74 62 83 42 '
               'L71 67 L60 75 Z', '#fff3d4')
        + line('M89 28 Q92 30 91 33', '#ffe1ce', 2))
    # The speckled maroon stripe hugs the diagonal from the nape to the crown.
    stripe = _cel(
        'M24 64 C27 34 48 21 70 15 C58 23 40 33 32 65 Z', '#ae3443', ink,
        oval(32, 43, 2.4, 2.6, '#fffada') + oval(39, 34, 2.5, 2.3, '#fffada')
        + oval(47, 27, 2.1, 1.9, '#fffada') + oval(55, 22, 1.4, 1.5, '#fffada'), 1.8)
    top = _cel(
        'M31 45 Q43 61 61 67 Q67 65 73 59 Q72 64 75 70 Q80 77 73 81 '
        'Q72 88 68 91 Q42 95 23 86 C22 69 27 54 31 45 Z', teal, seam,
        path('M23 86 Q24 60 31 45 Q30 83 58 87 L68 87 L68 92 L42 95 Z '
             'M46 78 Q58 81 64 74 Q62 86 46 78 Z', '#008999')
        + line('M46 78 Q58 82 64 74 M69 82 L73 81', seam, 1.8)
        + line('M69 66 Q69 70 72 73', '#76f8e6', 2.1))
    belt = _cel(
        'M24 85 Q46 92 69 88 L70 97 Q48 102 23 93 Z', '#fffae8', seam,
        path('M24 86 L37 89 L35 96 L23 93 Z', '#aedcda'), 2)
    skirt = _cel(
        'M23 93 Q45 101 70 96 Q74 105 85 110 Q80 111 79 116 '
        'C76 123 67 114 60 119 Q53 124 47 120 Q43 115 36 118 '
        'C29 121 27 114 24 112 Q19 111 15 108 Q22 103 23 93 Z', teal, seam,
        path('M23 93 Q30 97 39 97 Q30 102 32 118 L23 112 L15 108 Z '
             'M43 117 Q49 115 53 109 L51 121 Z M70 104 L80 113 L76 118 Z', '#008c9b')
        + line('M36 102 Q51 108 66 101', seam, 1.8)
        + line('M67 105 L73 111 M55 115 L58 112', '#73f4e3', 2.1))
    return Fish(
        '8', skin, ink, face + stripe + top + belt + skirt,
        eyes=((85, 20, 7.3, 7.4), (69, 19, 8.5, 8.2)), mouth=(72, 41, 13),
        near=(33, 61), far=(65, 70), hips=(49, 111, 11),
        lips='#e44947', expression='open', lashes=True, pupil=.48,
        fin='long', length=35, leg_width=7, knee=6, step=1.05)


def _nine():
    skin, ink = '#ff9b4e', '#652f28'
    sky, navy = '#61cef2', '#1d4565'
    dorsal = _cel(
        'M51 17 Q28 18 17 31 L25 29 Q14 36 11 45 L21 42 Q14 48 13 57 '
        'L22 53 L20 69 L38 66 Z', sky, navy,
        path('M42 20 Q27 28 20 57 L20 68 L34 62 Z', '#3099cb')
        + line('M25 29 L30 27 M21 42 L26 39 M22 53 L25 50', navy, 1.5))
    tail = _cel(
        'M30 90 Q23 100 10 95 Q12 113 20 120 Q26 122 34 105 Z', sky, navy,
        path('M26 94 L30 105 L24 118 Q22 111 17 98 Z', '#339bc6')
        + line('M17 104 L25 100 M20 111 L27 104', navy, 1.5))
    head = _cel(
        'M47 12 Q56 4 65 13 C77 25 86 44 92 59 Q98 73 78 77 '
        'C75 98 81 125 55 126 Q28 128 25 102 C20 67 23 33 47 12 Z',
        skin, ink,
        path('M47 12 Q25 48 36 98 Q39 125 66 124 Q28 135 25 102 '
             'C20 67 23 33 47 12 Z', '#e36c36')
        + path('M65 80 Q73 78 82 74 L77 80 Z', '#e1743c')
        + line('M60 14 Q66 17 71 26 M73 95 L73 101', '#ffce88', 2.5))
    # Three bands follow the changing curvature of the head and belly.
    bands = (
        _cel('M28.5 39 C51 37 70 42 82 38 L87 49 C75 51 58 49 26 51 Z',
             sky, navy, path('M29 39 L37 39 L34 50 L26 51 Z', '#349fce'), 1.65)
        + _cel('M23.5 82 Q49 88 77 82 L76.5 91 Q57 97 24 92 Z',
               sky, navy, path('M24 82 L33 84 L35 94 L24 92 Z', '#349fce'), 1.65)
        + _cel('M25.5 104 Q52 111 75 103 Q75 109 72 113 Q57 120 29 114 Z',
               sky, navy, path('M26 104 L37 106 L42 116 L29 114 Z', '#349fce'), 1.65))
    return Fish(
        '9', skin, ink, head + bands, eyes=((85, 45, 4.3, 7.9), (61, 44, 11, 11.2)),
        mouth=(76, 65, 15), near=(39, 69), far=(67, 80), hips=(51, 119, 10),
        back=dorsal + tail, lips=sky, expression='frown', whites='#fff792', pupil=.5,
        fin='fan', length=32, leg_width=6.8, knee=-3, foot='#43252b', width=56)


def _ten():
    gold, ink, orange = '#f6da40', '#45301c', '#ff731c'
    dorsal = _cel(
        'M21 79 Q21 46 41 32 C59 19 76 27 85 48 L68 73 Z', orange, '#803115',
        path('M21 79 Q20 51 36 37 Q28 50 32 70 Z', '#cf4d14')
        + line('M30 46 Q41 46 49 49 M37 37 Q46 38 57 45 M47 31 Q55 33 63 42 '
               'M58 29 Q65 32 71 41 M26 55 L39 56', '#ffca52', 1.8))
    tail = _cel(
        'M27 92 Q19 85 13 87 C8 90 9 102 13 106 Q12 119 18 121 '
        'Q24 121 33 115 Z', orange, '#803115',
        path('M13 105 L29 99 L31 113 L18 121 Q14 122 13 105 Z', '#ea5815')
        + line('M15 94 L24 97 M17 112 L26 108', '#ffbc47', 1.9))
    hem = _cel('M26 116 L67 116 L65 129 Q46 133 28 128 Z', orange, '#803115',
               path('M26 116 L67 116 L65 126 Q45 129 28 124 Z', '#da4b12'))
    shirt = _cel(
        'M25 121 C13 69 35 47 57 42 L74 96 Q66 104 68 121 Q47 126 25 121 Z',
        '#68758b', '#202438',
        path('M30 63 C20 100 35 122 66 119 Q47 126 25 121 Q18 84 30 63 Z '
             'M45 87 Q49 109 67 111 L70 99 Z', '#455065')
        + line('M43 111 Q52 115 65 110 M48 105 Q55 109 63 108', '#252636', 1.7)
        + path('M30 86 C37 73 46 76 46 86 L43 91', '#536076', '#202438', 2))
    face = _cel(
        'M46 53 C57 32 85 40 95 61 Q101 73 97 89 C92 103 72 109 56 101 '
        'C41 93 38 68 46 53 Z', gold, ink,
        path('M53 46 C40 67 52 105 83 101 Q68 108 56 101 C41 93 37 60 53 46 Z',
             '#d6a82a')
        + line('M72 45 Q79 46 83 50', '#fff696', 2.6)
        + line('M76 78 L77.5 77 M82 77 L83.5 78', ink, 2.1)
        + line('M74 89 L62 95 L58 89 Q62 90 66 89', ink, 1.75))
    return Fish(
        '10', gold, '#6d2817', hem + shirt + face,
        eyes=((90, 63, 7.1, 9.2), (64, 64, 11, 11.2)), mouth=(86, 87, 11),
        near=(41, 84), far=(72, 94), hips=(47, 125, 12), back=dorsal + tail,
        lips='#ff6721', expression='pursed', pupil=.48, arm=orange, fin='fan',
        length=32, legs=orange, leg_width=10, knee=1, foot='#37272d', step=.86, width=74)


def _twelve():
    skin, ink = '#e5daec', '#49384f'
    coral, seam = '#ff7466', '#782b39'
    dorsal = _cel(
        'M48 22 L37 11 Q30 11 27 16 L31 19 Q21 16 17 26 L21 27 '
        'Q13 30 12 49 L15 51 Q10 52 13 67 Q16 94 32 112 L47 95 Z',
        '#ffb578', '#773b32',
        path('M42 22 Q10 47 32 111 L46 100 Z', '#e57d52')
        + line('M30 19 L36 24 M20 27 L30 32 M16 39 L28 42 M15 51 L24 53 '
               'M16 66 L25 64 M20 81 L26 78 M25 94 L31 90', '#ca6245', 1.6)
        + line('M16 43 L16 46 M21 23 L24 22', '#ffe8af', 1.8))
    body = _cel(
        'M85 29 C81 11 58 5 44 14 C23 27 19 63 26 88 '
        'C30 105 36 123 55 124 C79 126 86 103 85 69 Q83 46 85 29 Z',
        skin, ink,
        path('M44 14 Q26 33 32 72 C35 94 41 110 63 116 L43 117 '
             'Q14 88 27 41 Q32 21 44 14 Z', '#b5a7d1')
        + path('M39 39 Q46 50 61 45 Q46 55 39 39 Z', '#c4afcf')
        + line('M39 37 Q45 48 58 45', '#77657d', 1.7)
        + path('M69 34 Q65 36 61 44 L65 46 Q66 40 69 34 Z',
               '#d7aabf', '#815565', 1.35)
        + line('M66 15 Q73 17 76 21 M81 71 Q82 80 80 89', '#fffcff', 2.3))
    # A thin tie passes around the ribcage behind the two coral discs.
    top = (line('M25 51 Q51 67 85 59', seam, 3.8)
           + line('M25 51 Q51 67 85 59', '#dd5c54', 1.5)
           + oval(60, 60, 9.5, 10.1, coral, seam, 2)
           + oval(84, 59, 4.5, 9.3, coral, seam, 2)
           + path('M52 59 Q57 68 68 63 Q65 70 59 69 Q52 68 52 59 Z '
                  'M81 57 Q82 64 87 63 Q83 72 81 57 Z', '#dc4d52')
           + line('M60 53 Q64 53 65 56 M85 54 L85.5 56', '#ffc2a3', 1.8))
    bottom = _cel(
        'M28 95 C45 91 59 112 83 99 Q78 125 55 124 Q43 124 39 113 '
        'Q37 105 29 101 Z', coral, seam,
        path('M29 96 Q38 94 45 100 Q47 119 69 121 Q47 130 39 113 Q37 105 29 101 Z',
             '#de5154')
        + line('M78 105 Q76 111 71 114', '#ffbb9b', 2))
    return Fish(
        '12', skin, ink, body + top + bottom, eyes=((57, 22, 7.7, 7),),
        mouth=(75, 34, 8), near=(37, 55), far=(74, 65), hips=(55, 116, 10),
        back=dorsal, lips='#eb9aa7', lashes=True, pupil=.55, whites='#e3fff6',
        fin='fan', length=35, leg_width=9.6, knee=-6, step=.93, width=58)


def _thirteen():
    mint, ink = '#9fe5ad', '#183e34'
    fin, stripe = '#539878', '#b6d665'
    dorsal = _cel(
        'M38 23 Q21 26 14 60 Q18 64 12 69 Q10 71 14 73 L35 82 Z',
        fin, ink,
        path('M35 25 Q22 40 22 77 L34 82 Z', '#36705a')
        + line('M25 33 L33 36 M20 42 L29 45 M17 51 L28 53 M16 60 L27 61 '
               'M15 70 L28 68', stripe, 2))
    face = _cel(
        'M30 92 C24 78 22 44 32 24 C44 1 61 7 73 19 Q79 24 88 25 '
        'Q94 37 84 43 C78 53 87 67 80 88 Q64 105 30 92 Z', mint, ink,
        path('M47 10 C31 21 30 60 37 75 Q43 89 73 92 Q49 101 30 92 '
             'C24 78 22 44 32 24 Q38 13 47 10 Z', '#69bb90')
        + path('M40 34 Q45 54 62 49 Q42 57 40 34 Z', '#83ce98')
        + line('M40 31 Q39 51 59 49', '#37634d', 1.9)
        + line('M54 12 L58 13 M78 57 Q81 70 78 78', '#d5ffd9', 2.5))
    # The white flower print is cut off at the waistband, pocket and leg hems.
    shorts = _cel(
        'M28 85 Q46 101 81 85 L78 99 L78 118 Q69 121 56 119 L55 115 L53 120 '
        'Q40 122 26 119 Q30 102 28 85 Z', '#243e9b', '#151e40',
        path('M28 85 Q46 101 81 85 L80 91 Q60 102 38 96 L36 120 L26 119 '
             'Q30 102 28 85 Z', '#162767')
        + path('M36 91 Q45 94 55 93 Q60 100 53 100 Q55 109 49 109 '
               'Q43 109 44 100 Q36 102 36 91 Z '
               'M27 109 Q33 112 33 103 C34 95 43 99 40 106 Q47 107 44 114 '
               'L40 120 L27 119 Z M61 120 Q59 114 66 114 Q65 105 72 107 '
               'Q76 108 74 114 L78 113 L78 118 Q69 121 61 120 Z', '#fcfff3')
        + line('M53 119 L55 109 M61 96 L58 102 M63 96 L65 102', '#121c3d', 2)
        + line('M61 96 L59 100 M63 96 L65 100', '#acb7e5', 1.1))
    return Fish(
        '13', mint, ink, face + shorts, eyes=((72, 18, 5.2, 4.4), (57, 23, 7.6, 6)),
        mouth=(79, 32, 7.5), near=(36, 54), far=(74, 56), hips=(51, 113, 12),
        back=dorsal, lips='#41966c', expression='frown', whites='#ffda54', pupil=.52,
        fin='long', arm='#7eba75', length=29, legs=fin, foot='#96c777', leg_width=9,
        knee=11, width=57)


def _fourteen():
    skin, ink = '#ff97d2', '#56234d'
    red, seam = '#ff413e', '#721f34'
    dorsal = _cel(
        'M43 16 Q22 21 11 37 L20 34 Q12 45 12 58 L17 53 Q14 64 20 73 L23 68 '
        'Q23 77 30 81 Z', '#ffb648', '#6b3631',
        path('M41 18 Q24 32 23 68 L28 79 Z', '#ee7729')
        + line('M20 34 L27 30 M17 53 L23 46 M23 68 L26 62', '#c75d28', 1.8)
        + line('M17 33 L24 27', '#ffde8a', 1.9))
    face = _cel(
        'M30 86 C31 65 23 27 39 15 Q49 6 65 11 C83 16 81 32 83 53 '
        'Q85 79 82 106 Q55 126 28 107 Z', skin, ink,
        path('M46 11 Q32 19 38 63 C40 89 35 104 61 113 L44 115 L28 107 '
             'L30 86 C31 65 23 27 39 15 Z', '#dc62a8')
        + line('M37 40 Q35 57 44 55', '#89376d', 1.6)
        + path('M61 45 Q56 47 51 55 L55 57 Q58 50 61 45 Z',
               '#ec75ac', '#8e385f', 1.5)
        + line('M59 13 L62 14 M79 47 L80 55 M79 80 L78 100', '#ffdeec', 2.1))
    top = (line('M29 65 Q56 69 84 65', seam, 3.6)
           + line('M32 65 Q56 69 84 65', '#ff7663', 1.4)
           + oval(55, 67, 8.3, 8.7, red, seam, 2)
           + oval(78, 66, 7.7, 8.5, red, seam, 2)
           + path('M48 66 Q52 74 62 70 Q53 80 48 66 M72 66 Q76 73 84 69 '
                  'Q75 79 72 66', '#df203b')
           + line('M55 61 Q58 61 59 63 M78 60 Q81 60 82 63', '#ffad86', 1.7))
    skirt = _cel(
        'M28 104 Q52 118 82 104 Q90 109 93 115 L87 116 Q88 124 80 121 '
        'L75 127 L67 124 Q61 134 56 127 L49 130 Q46 123 39 127 Q35 130 33 123 '
        'L24 126 L25 120 Q15 121 16 116 Q20 110 28 104 Z', red, seam,
        path('M28 104 L39 109 Q29 113 25 120 L17 119 L16 116 Z '
             'M33 123 L41 115 L39 127 Z M56 127 L60 117 L61 130 Z '
             'M77 113 L86 121 L80 121 Z', '#d81d46')
        + line('M44 111 Q57 114 69 110 M79 110 L84 114', '#ff9778', 2))
    return Fish(
        '14', skin, ink, face + top + skirt,
        eyes=((76, 25, 7.9, 8.4), (54, 27, 9, 9.5)), mouth=(70, 46, 9.7),
        near=(39, 68), far=(75, 75), hips=(54, 120, 12),
        back=dorsal, lips='#ffab50', expression='pursed', whites='#fffae3', pupil=.5,
        lashes=True, fin='fan', length=29, leg_width=6, knee=4, foot='#442032', width=56)


def _fifteen():
    green, ink = '#64db75', '#184630'
    violet, hem = '#af9de5', '#372a61'
    # Keep the shorts and their two little cuffs tucked under the heavy chin.
    shorts = _cel(
        'M18 88 L73 99 Q71 116 61 120 L60 125 Q55 127 49 126 L48 122 L45 122 '
        'L44 127 L33 127 L32 122 Q17 117 18 88 Z', violet, hem,
        path('M18 88 L73 99 L71 106 Q58 113 31 107 Q34 119 40 122 L33 122 '
             'Q17 115 18 88 Z', '#7867b0')
        + path('M22 104 Q27 107 30 100 L37 104 Q34 109 40 109 '
               'C46 113 40 118 36 115 Q32 118 30 113 Q23 115 22 104 Z '
               'M49 120 Q44 116 49 113 Q53 109 56 113 Q57 106 64 109 Q68 113 62 116 '
               'Q65 120 57 120 Q52 123 49 120 Z', '#fffcfa')
        + line('M32 122 L44 122 M49 122 L60 121', hem, 1.6))
    contour = (
        'M15 88 Q10 83 12 77 Q9 73 11 67 Q8 63 11 58 Q9 53 12 48 '
        'Q10 43 14 39 Q12 34 16 31 Q16 26 21 25 Q23 20 29 21 Q36 17 48 20 '
        'L44 17 Q50 15 57 19 Q56 15 51 10 Q60 10 66 18 Q69 16 64 8 '
        'Q72 10 76 20 Q79 17 77 10 Q83 14 84 23 C94 32 86 59 89 78 '
        'Q90 85 97 89 Q99 95 92 98 C81 100 76 109 59 109 Q24 111 15 88 Z')
    body = _cel(
        contour, green, ink,
        path('M15 88 Q10 83 12 77 Q9 73 11 67 Q8 63 11 58 Q9 53 12 48 '
             'Q10 43 14 39 Q12 34 16 31 Q16 26 21 25 Q23 20 29 21 '
             'Q23 24 24 29 Q20 31 21 37 Q17 41 20 46 Q16 54 19 61 '
             'C18 84 34 109 72 106 Q29 120 15 88 Z', '#2ba365')
        + path('M71 80 Q73 87 91 85 L89 78 Z M66 94 L71 90 L77 91 L71 91 Z',
               '#3bb469')
        + line('M84 26 Q89 34 86 50 M86 56 L85 62', '#adff9a', 2.4)
        + line('M18 73 Q18 81 24 88 M34 70 Q37 68 40 69', '#208d54', 1.7)
        + oval(37, 63, 1.7, 1.3, '#3abb60')
        + oval(42, 60, 1.3, 1.2, '#3abb60')
        + line('M69 94 L68 91 Q74 87 80 90', ink, 1.7))
    return Fish(
        '15', green, ink, shorts + body,
        eyes=((87, 77.5, 4.4, 5.2), (75, 77.5, 5.5, 6.1)), mouth=(86, 90, 7),
        near=(41, 79), far=(72, 91), hips=(46, 120, 8),
        lips='#26b66c', expression='pursed', whites='#ff9838', lids=.34, pupil=.33,
        fin='fan', length=27, leg_width=6, knee=4, foot='#236044', step=.79, width=61)


def _sixteen():
    slate, ink = '#758ba3', '#242444'
    lavender, seam = '#ae93fc', '#432373'
    dorsal = _cel(
        'M57 39 Q41 28 28 29 L28 35 Q9 42 10 69 L11 89 Q17 94 28 93 Z',
        lavender, seam,
        path('M46 35 Q24 45 21 92 L32 92 Z', '#8260d5')
        + line('M28 35 L45 39 M19 43 L37 46 M13 53 L31 55 M11 64 L28 63 '
               'M11 74 L27 71 M12 84 L26 80', '#6c45aa', 1.5)
        + line('M15 57 Q15 50 21 45', '#d2c2ff', 1.8))
    shorts = _cel(
        'M22 99 Q14 100 19 107 L23 109 Q27 122 42 126 L42 130 L53 130 L54 127 '
        'L57 127 L58 130 L68 129 L67 124 Q77 121 82 110 Q88 106 84 100 Z',
        '#a9df24', '#35511d',
        path('M22 99 Q14 100 19 107 L23 109 Q27 122 42 126 L42 130 L47 130 '
             'L48 124 Q36 119 35 108 Q64 114 83 103 Z', '#72b62b')
        + line('M22 108 L27 110 M74 113 L82 110 M54 127 L50 127', '#426421', 1.5)
        + line('M72 115 L67 119', '#e2ff66', 2.3))
    spots = [(28, 91, 2, 4), (36, 97, 2.3, 3.2), (35, 83, 2.8, 4.5),
             (31, 72, 1.6, 3.1), (39, 69, 2.7, 4.8), (40, 56, 1.9, 3.4),
             (91, 75, 2.1, 3.7), (87, 84, 1.8, 3.2), (84, 73, 2.5, 4.6)]
    body = _cel(
        'M21 99 C21 68 37 31 66 30 C89 28 101 49 97 71 Q94 88 83 102 '
        'Q52 113 21 102 Z', slate, ink,
        path('M21 99 C21 68 37 31 66 30 C38 37 32 78 35 93 Q51 105 85 99 '
             'Q61 115 21 102 Z', '#4f6589')
        + ''.join(turn(oval(x, y, rx, ry, '#582884'), -10, x, y)
                  for x, y, rx, ry in spots)
        + line('M78 36 Q88 40 91 49', '#bfd6e9', 2.6)
        + line('M49 54 Q53 72 75 78', '#503b76', 1.8)
        + line('M59 74 Q64 78 69 78', '#5c6e94', 1.5))
    return Fish(
        '16', slate, ink, shorts + body, eyes=((66, 45, 11.6, 10.1),),
        mouth=(83, 61, 8.5), near=(51, 82), far=(72, 94), hips=(54, 123, 8),
        back=dorsal, lips='#8d7ce2', expression='pursed', pupil=.56, arm=lavender,
        fin='fan', length=30, legs=lavender, foot='#8055c9', leg_width=8, knee=1,
        step=.77, width=74)


def _seventeen():
    honey, ink = '#ffbd6c', '#673122'
    orange, black = '#ff7a21', '#201c2b'
    dorsal = _cel(
        'M37 33 Q15 37 16 68 Q17 92 32 101 L41 72 Z', orange, '#723027',
        path('M35 35 Q18 60 30 99 L40 86 Z', '#dd521b')
        + line('M22 47 L31 44 M19 57 L29 53 M19 67 L29 63 M20 77 L30 73 '
               'M24 89 L34 84', '#ffb841', 1.8))
    cap = _cel(
        'M35 34 L34 15 Q51 6 72 14 L72 34 Z', '#8cc3aa', '#193c39',
        path('M35 34 L34 15 Q38 12 45 12 L43 33 Z', '#579881')
        + line('M54 14 Q63 13 68 16', '#c4f4cf', 2.1)
        + path('M35 25 Q53 20 72 25 L72 34 L35 34 Z', black))
    brim = _cel(
        'M9 35 C10 25 96 23 99 34 Q100 44 54 44 Q8 44 9 35 Z',
        '#508875', '#193c39',
        path('M9 35 C10 25 96 23 99 34 Q58 26 9 35 Z', '#9cd6b7')
        + line('M9 35 Q58 26 99 34', '#1d4940', 1.7)
        + line('M64 28 Q78 28 88 30', '#d5ffd9', 1.6))
    hat = transform(turn(cap + brim, -13, 54, 35), 'translate(0 -2)')
    head = _cel(
        'M26 73 Q24 49 45 38 C65 26 88 31 92 54 Q95 70 84 84 Q61 103 26 73 Z',
        honey, ink,
        path('M26 73 Q24 49 45 38 C60 26 79 31 84 39 Q61 31 44 48 Q31 59 40 81 Z',
             '#ec8d44')
        + line('M69 58 L69.5 57 M74 56 L75 57', ink, 1.7)
        + path('M65 66 Q60 68 59 74 L63 75 Q64 71 65 66 Z',
               '#ee8240', '#99401e', 1.5)
        + line('M87 49 L88 54', '#ffe1a3', 2.1))
    suit = _cel(
        'M26 63 Q39 54 50 70 C64 89 80 83 89 74 Q85 99 69 115 L72 123 '
        'L56 126 L54 122 L53 126 Q44 127 35 124 L38 118 Q22 94 26 63 Z',
        '#fffdf4', black,
        path('M26 63 Q30 60 37 61 Q22 87 45 117 L43 125 L35 124 L38 118 '
             'Q22 94 26 63 Z', '#bbc7d1')
        + path('M26 80 Q52 98 87 84 L83 94 Q56 110 27 91 Z '
               'M30 101 Q51 113 79 102 L71 113 Q52 122 36 113 Z', '#171824')
        + line('M38 118 L43 120 M54 122 L59 121 M64 116 L69 115', '#474251', 1.5)
        + oval(39, 78, 9.5, 12, honey, ink, 1.8))
    return Fish(
        '17', honey, ink, head + suit + hat,
        eyes=((81, 47, 5.4, 6.6), (60, 51, 8.4, 8.4)), mouth=(76, 67, 12),
        near=(38, 77), far=(76, 83), hips=(53, 118, 10), back=dorsal,
        lips='#ed611e', expression='frown', pupil=.52, arm=orange, fin='paddle',
        length=25, legs=orange, foot=orange, leg_width=8.5, knee=3, width=59)


def _eighteen():
    olive, ink = '#d7c653', '#453328'
    streak, spot = '#eb7832', '#f35722'
    dorsal = _cel(
        'M57 16 L28 8 Q33 14 25 16 C11 18 27 28 23 33 Q15 39 21 44 '
        'Q25 47 19 52 Q15 56 21 63 Q23 66 18 70 Q15 74 20 78 Q23 81 19 87 '
        'Q16 91 23 96 L35 100 Z', '#c8b545', ink,
        path('M42 13 Q23 35 22 94 L35 100 L52 16 Z', '#ae9c3d')
        + line('M26 18 L39 22 M23 26 L36 29 M23 35 L32 37 M23 46 L30 47 '
               'M20 55 L29 57 M20 65 L28 66 M20 73 L27 75 M21 86 L27 86', streak, 2))
    face = _cel(
        'M22 96 C24 69 25 20 54 15 C73 11 86 39 89 61 L94 101 Q90 122 59 123 '
        'Q33 124 22 109 Z', olive, ink,
        path('M22 96 C24 69 25 20 54 15 Q32 25 33 88 Q35 119 77 120 '
             'Q39 130 22 109 Z', '#aa993b')
        + path('M40 23 Q54 19 65 34 Q52 25 40 23 Z M48 18 Q62 19 70 32 '
               'Q57 21 48 18 Z M56 16 Q68 16 75 31 Q63 20 56 16 Z', streak)
        + turn(oval(50, 36, 5, 2.9, spot), 19, 50, 36)
        + oval(55, 42, 3.5, 1.7, spot) + oval(43, 40, 2.7, 1.9, spot)
        + turn(oval(48, 96, 4.2, 2.4, spot), 29, 48, 96)
        + oval(43, 100, 2.7, 1.6, streak)
        + line('M64 101 L53 114 L49 106 Q55 105 58 102', ink, 1.9)
        + line('M76 37 L79 43 M83 111 L77 115', '#ffee8b', 2.3))
    # The arms and bridge sit on the same foreground plane as the frames.
    frame = '#171422'
    glasses = (
        path('M34 67 Q20 67 10 73 L10 82 Q22 75 34 74 Z', frame, frame, 1.4)
        + line('M64 70 Q67 68 71 70 M96 66 L98 67', frame, 4.2)
        + line('M33 51 Q47 46 63 49 L66 87 Q51 90 35 89 Z '
               'M70 49 Q84 48 95 52 L97 85 Q85 88 71 86 Z', frame, 4)
        + line('M37 51 L43 50 M73 50 L78 50', '#664d5a', 1.3))
    return Fish(
        '18', olive, ink, face, eyes=((84, 68, 10.3, 13.1), (50, 69, 11.4, 14)),
        mouth=(79, 100, 13.5), near=(38, 94), far=(73, 100), hips=(56, 115, 13),
        back=dorsal, detail=glasses, lips='#ff581c', expression='pursed',
        whites='#ff974e', pupil=.57, fin='fan', length=30, leg_width=9,
        knee=9, foot='#211a23', width=61)


FISH = [
    _suzy(), _suzy(ginger=True), _eight(), _nine(), _ten(), _twelve(),
    _thirteen(), _fourteen(), _fifteen(), _sixteen(), _seventeen(), _eighteen(),
]
