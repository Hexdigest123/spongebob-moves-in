"""Downtown residents, incidentals 99–110. Coordinates are in the rest pose."""
from design import Fish, line, oval, path, transform, turn, tint


def _cel(contour, color, ink, paint):
    """Keep the ink on top of the shadow and reflected light at the edges."""
    return path(contour, color) + paint + line(contour, ink, 2.2)


def _pleats():
    skin, ink = '#aba5ef', '#332e62'
    slacks, seam = '#e6c6b5', '#563745'
    dorsal = _cel(
        'M42 25 Q18 51 35 101 L44 85 Z', '#c5c6fc', ink,
        path('M42 25 Q18 51 35 101 Q25 58 42 25', '#9093da')
        + line('M32 43 L40 45 M29 56 L39 57 M29 70 L39 69 M31 83 L40 80', '#f9f8ff', 1.8))
    body = _cel(
        'M35 88 C36 58 29 14 54 13 C81 9 75 37 78 68 Q79 79 77 88 Z',
        skin, ink,
        path('M35 88 C36 58 29 14 54 13 C38 21 43 48 44 87 Z', '#817bc5')
        + line('M48 22 Q41 29 42 55', '#d2ceff', 1.7)
        + line('M74 51 L74 61 M75 77 L74 82', '#f6f1ff', 2)
        + turn(oval(69, 70, 4.1, 5.8, '#5d4bab'), -9, 69, 70)
        + oval(64, 63, 2.8, 3.6, '#7360c7')
        + oval(70, 58, 2.3, 3.4, '#5847a6')
        + oval(65, 79, 2.6, 3.6, '#5c4ba7')
        + line('M51 29 Q55 34 61 31 M69 30 Q72 32 74 29', '#5b4c91', 1.5)
        + path('M53 39 Q46 43 46 53 Q49 55 49 52 Q49 46 54 42', '#c4b8ff', '#514f7c', 1.55)
        + line('M59 48 Q65 53 72 49 M62 53 Q65 55 68 54', '#503d84', 1.6))
    pants = _cel(
        'M35 84 Q56 88 77 84 C80 94 78 109 72 120 Q65 126 43 124 Q32 122 32 107 Q32 94 35 84 Z',
        slacks, seam,
        path('M35 84 L46 86 C43 102 39 115 52 124 L43 124 Q32 122 32 107 Q32 94 35 84',
             '#c3968c')
        + path('M37 87 Q59 92 77 86 L77 89 Q57 94 37 90', '#ca9e92')
        + line('M35 87 Q57 92 77 87', '#99675e', 1.45)
        + line('M46 89 Q44 97 46 106 M55 90 Q56 98 55 103 M63 89 Q65 104 60 117'
               ' M67 89 Q69 108 63 108 M72 89 L73 101', '#805454', 1.6)
        + line('M49 91 Q48 99 49 103 M70 93 L70 98 M76 92 Q77 105 72 114', '#ffedda', 1.75)
        + oval(64, 87.6, 2, 1.8, '#fac353', seam, 1.3))
    return Fish('99', skin, ink, body + pants,
                eyes=((71, 18, 7.3, 8.6), (57.5, 18.5, 8.4, 9.5)),
                mouth=(66, 39, 13), near=(41, 58), far=(71, 57), hips=(55, 117, 10),
                back=dorsal, lips='#e3ddff', length=49, arm='#c6c6fc',
                legs=slacks, leg_width=8, foot=skin, knee=7, step=.86)


def _lime_tee():
    skin, ink = '#adc7db', '#263b54'
    shirt, hem = '#d1df70', '#394327'
    pants = '#6e812b'
    head = _cel(
        'M35 58 C36 48 29 19 43 15 C67 8 76 29 78 55 L72 62 L42 63 Z',
        skin, ink,
        path('M35 58 C36 48 29 19 43 15 Q39 31 44 46 Q47 56 70 56 L70 61 L38 61 Z',
             '#7a9cb9')
        + path('M39 26 Q56 22 70 27 C72 37 60 39 55 34 Q43 39 39 26', '#98b7cf')
        + line('M42 30 Q48 36 56 32 M61 32 Q66 36 70 31', '#537590', 2)
        + line('M39 32 Q42 37 47 37', '#698aa2', 1.35)
        + path('M51 42 Q46 44 45 53 Q48 55 48 52 Q48 48 53 45', '#80abcc', '#36587a', 1.7)
        + line('M74 47 L75 52 Q72 54 67 54', '#e4faff', 2))
    trousers = _cel(
        'M32 97 L78 97 Q78 109 70 116 Q59 120 42 118 Q33 114 32 97 Z',
        pants, '#283518',
        path('M32 97 L78 97 L77 103 Q61 108 43 105 Q44 114 54 118 L42 118 Q33 114 32 97',
             '#506025')
        + line('M62 105 L62 117 M67 105 Q67 112 63 112', '#414d1e', 1.6)
        + line('M74 104 Q73 109 70 112', '#adc155', 2))
    tee = _cel(
        'M34 54 C42 59 65 61 78 53 Q83 73 79 99 Q61 106 31 99 Q26 70 34 54 Z',
        shirt, hem,
        path('M34 54 L45 58 C39 66 40 77 42 91 Q43 98 65 102 Q47 103 31 99 Q26 70 34 54',
             '#a9b954')
        + line('M36 58 Q56 66 77 57 M34 96 Q41 99 51 98', '#909f3e', 1.7)
        + line('M76 62 Q79 75 76 90 M76 94 L75 97', '#fbffb0', 2.3)
        + line('M44 74 Q46 81 42 85', '#9caa4a', 1.7))
    return Fish('100', skin, ink, head + trousers + tee,
                eyes=((64.5, 20, 8.2, 9.3), (49, 19.5, 9.8, 10.4)),
                mouth=(65.5, 42, 13), near=(37, 63), far=(73, 63), hips=(56, 112, 11),
                lips='#6bb9e7', fin='long', length=49, sleeve=shirt,
                legs=pants, leg_width=7, shoes='#241f29', knee=1, step=.94)


def _crop_top():
    skin, ink = '#ff9d5a', '#6b2a25'
    top, seam = '#53c9e6', '#174c61'
    torso = _cel(
        'M39 103 Q37 89 40 74 C44 59 31 29 44 16 C52 10 71 12 73 22 '
        'C77 39 69 60 71 74 Q75 92 73 104 Q58 113 39 103 Z',
        skin, ink,
        path('M39 103 Q37 89 40 74 C44 59 31 29 44 16 L53 15 Q47 29 50 38 '
             'C43 43 51 48 49 51 C44 56 51 61 49 70 Q43 90 51 106 Z', '#e7683a')
        + line('M70 39 Q70 50 67 59 M69 85 Q71 91 70 97', '#ffd6a2', 2.1)
        + line('M56 96 Q59 100 62 96 M59 96 L59 98', '#903f25', 1.45))
    shirt = _cel(
        'M40 66 Q56 71 70 65 Q74 73 74 81 Q58 86 39 82 Q38 74 40 66 Z', top, seam,
        path('M40 66 L50 68 Q47 73 49 83 L39 82 Q38 74 40 66', '#289dbc')
        + line('M43 69 Q57 74 69 68', '#288ead', 1.6)
        + line('M69 70 Q71 74 71 79 L63 81', '#baf9ff', 1.8))
    shorts = _cel(
        'M38 100 Q57 106 74 99 Q76 109 73 117 L61 119 L59 113 L54 114 L53 121 '
        'L38 120 Q36 109 38 100 Z', '#078699', '#103d51',
        path('M38 100 Q57 106 74 99 L74 103 Q63 109 46 107 L46 120 L38 120 Q36 109 38 100',
             '#006175')
        + line('M40 103 Q58 109 73 102 M54 114 L50 110 M59 113 L63 111', '#114f60', 1.6)
        + line('M71 106 L70 114 L64 115 M50 115 L49 118 L44 118', '#6adee1', 1.7))
    return Fish('101', skin, ink, torso + shirt + shorts,
                eyes=((66.5, 17.5, 7.1, 7.7), (54.5, 17.7, 7.7, 8.1)),
                mouth=(64, 32, 11), near=(46, 73), far=(65, 73), hips=(56, 109, 10),
                lips='#c8adf1', expression='pursed', fin='long', length=49, arm='#eb793c',
                legs='#ed8042', leg_width=5.8, knee=5, step=1.05)


def _tutu():
    skin, ink = '#8dceee', '#1d3f60'
    dress, seam = '#b1a0ea', '#392b64'
    back = _cel(
        'M43 53 Q18 65 34 99 L43 85 Z', '#67a3d8', ink,
        line('M32 66 L37 67 M30 75 L35 76 M31 85 L37 84', '#acdcff', 1.5))
    head = _cel(
        'M34 92 C33 78 29 46 46 45 C67 42 79 68 77 90 L67 95 Z', skin, ink,
        path('M34 92 C33 78 29 46 46 45 Q33 55 42 90 Z', '#559ccc')
        + line('M47 48 Q55 47 60 52 M73 78 L74 83', '#dcf8ff', 2.1)
        + line('M42 72 Q47 77 53 73 M63 71 Q68 76 72 71', '#355b80', 1.6)
        + line('M46 77 Q48 78 50 77', '#4b7f9f', 1.25)
        + line('M47 80 Q44 83 46 85 L48 85', '#355b80', 1.55))
    skirt = _cel(
        'M36 108 C27 108 17 114 20 117 C22 120 29 117 31 122 C35 130 40 121 48 126 '
        'Q54 131 61 126 C67 121 74 130 79 122 C82 115 92 119 92 115 Q91 110 74 108 Z',
        dress, seam,
        path('M36 108 C27 108 17 114 20 117 C22 120 29 117 31 122 C35 130 40 121 48 126 '
             'Q54 131 61 126 Q54 128 50 121 L38 114 L45 110 Z', '#8676c7')
        + path('M37 109 Q55 115 75 109 L80 113 Q48 124 31 113 Z', '#927bd5')
        + line('M44 116 Q39 117 38 120 M68 116 L71 120', '#7760b3', 1.7)
        + line('M58 120 L58 124 M77 114 L81 115 M84 113 L87 114', '#eee2ff', 2))
    bodice = _cel(
        'M33 87 Q53 90 78 86 Q80 99 76 111 C66 118 46 119 34 111 Q31 99 33 87 Z',
        dress, seam,
        path('M33 87 L43 88 Q40 110 52 116 Q40 115 34 111 Q31 99 33 87', '#8676c7')
        + line('M37 90 Q56 93 76 89', '#d6c3fd', 1.8)
        + line('M75 92 Q76 100 73 109 L69 111', '#eee0ff', 2))
    return Fish('102', skin, ink, head + skirt + bodice,
                eyes=((66, 63, 7.4, 8.1), (49.5, 65.5, 8.4, 8.7)),
                mouth=(63, 81, 11), near=(39, 94), far=(71, 94), hips=(55, 120, 10),
                back=back, lips='#5086ad', fin='long', length=22, leg_width=5.7, knee=2,
                shoes='#fffcff', step=.73, width=54)


def _slate():
    skin, ink = '#ac889a', '#47273d'
    rays, lip = '#edc7d7', '#ffdfed'
    pants, seam = '#39576b', '#15293d'
    dorsal = _cel(
        'M40 23 C33 38 21 51 21 65 Q22 77 40 95 L46 52 Z', rays, ink,
        path('M40 23 C33 38 21 51 21 65 Q22 77 40 95 Q12 60 40 41 Z', '#ce96af')
        + line('M30 43 L39 48 M25 53 L39 55 M22 65 L38 64 M25 74 L37 71 M30 82 L39 77',
               '#a46586', 2)
        + line('M25 61 L30 61 M28 71 L31 70', '#fff9ff', 1.8))
    body = _cel(
        'M37 95 C32 74 31 18 49 14 C67 10 76 27 76 47 Q77 67 72 92 Q64 101 37 95 Z',
        skin, ink,
        path('M37 95 C32 74 31 18 49 14 C41 31 40 66 46 82 Q49 91 71 89 L68 96 L40 97 Z',
             '#855e7a')
        + path('M51 35 Q44 39 44 48 L47 49 Q48 40 54 38', '#d2a7b8', '#654056', 1.7)
        + line('M72 44 Q74 55 71 67 M70 74 L69 81', '#e3bcca', 2.3)
        + line('M57 87 Q61 89 65 86', '#e5b7c3', 1.6)
        + oval(61, 85, 3.4, 1.7, ink)
        + line('M59 83 L60 85', '#603d54', 1.5))
    slacks = _cel(
        'M36 94 Q50 99 73 94 Q77 110 67 117 C44 124 31 118 36 94 Z', pants, seam,
        path('M36 94 Q50 99 73 94 L73 101 Q56 105 44 101 Q43 116 57 118 Q33 121 36 94',
             '#254359')
        + line('M60 100 Q64 112 57 118 M66 99 L66 108 L62 110', seam, 1.7)
        + line('M70 101 Q71 108 67 112', '#7296aa', 2))
    belt = _cel(
        'M35 90 Q55 96 73 89 L74 96 Q58 102 35 96 Z', '#181a2b', '#161425',
        path('M54 93 L66 92 L66 98 L54 99 Z', '#9cb2c9', '#1b2233', 1.35)
        + line('M56 95 L63 94', '#fff8ef', 1.8))
    return Fish('106', skin, ink, body + slacks + belt,
                eyes=((63, 18.5, 7.3, 8.3), (50.5, 18.5, 7.4, 9.2)),
                mouth=(64, 35, 12), near=(41, 54), far=(70, 54), hips=(54, 113, 9.5),
                back=dorsal, lips=lip, expression='pursed', fin='tiny', length=15,
                arm=rays, legs=pants, leg_width=5.8, foot=rays, knee=4)


def _steve(key):
    # Steve and his two color variants share the sloping crown and high waist.
    if key == '107':
        skin, ink, shadow, light = '#c9bd59', '#493516', '#a18637', '#fff4a8'
        fin, ray, stripe = '#d09939', '#c09435', '#825526'
        lip, pants, seam = '#d99c36', '#0872c5', '#102f57'
    elif key == '107B':
        skin, ink, shadow, light = '#9bdef4', '#163d5a', '#5baecf', '#eaffff'
        fin, ray, stripe = '#95daae', '#c8e368', '#2d9fc6'
        lip, pants, seam = '#51bde1', '#c46d32', '#582a22'
    else:
        skin, ink, shadow, light = '#ffa060', '#69271c', '#ed6938', '#ffddab'
        fin, ray, stripe = '#ffae75', '#ffba72', '#f26727'
        lip, pants, seam = '#f77927', '#717a89', '#2a293c'
    dorsal = _cel(
        'M36 31 C34 46 20 62 37 87 L45 56 Z', ray, ink,
        line('M33 46 L39 47 M31 56 L39 57 M31 66 L39 66 M33 76 L40 75',
             stripe, 1.7 if key == '107' else 3.5)
        + line('M33 51 L36 51 M31 61 L35 61 M32 71 L36 71', tint(ray, .52), 1.5))
    body = _cel(
        'M34 88 C31 74 36 54 34 36 C33 18 39 9 50 9 C70 9 79 32 77 55 '
        'Q75 71 76 87 Q66 96 34 88 Z', skin, ink,
        path('M34 88 C31 74 36 54 34 36 C33 18 39 9 50 9 C37 18 43 37 43 49 '
             'C43 66 39 81 53 90 Z', shadow)
        + line('M48 13 Q56 11 63 18 M73 60 Q72 71 73 80 M73 83 L72 85', light, 2.2)
        + line('M39 41 Q40 52 38 60', tint(skin, .28), 1.7))
    trousers = _cel(
        'M33 86 Q56 94 76 85 Q76 98 72 110 Q64 114 40 112 Q33 108 33 86 Z', pants, seam,
        path('M33 86 Q56 94 76 85 L75 93 Q65 99 43 96 Q42 109 52 112 L40 112 Q33 108 33 86',
             tint(pants, -.26))
        + line('M62 95 Q64 106 60 112 M66 95 Q67 102 63 104', tint(pants, -.49), 1.75)
        + line('M72 95 L70 106 L67 108', tint(pants, .49), 2))
    belt = _cel(
        'M33 85 C43 90 67 90 76 84 L76 89 C69 95 43 96 33 90 Z', '#201d29', '#161622',
        path('M55 89 L67 88 L67 93 L55 94 Z', '#91b2c5', '#182237', 1.35)
        + line('M57 90.5 L64 90', '#fffefa', 1.8))
    return Fish(key, skin, ink, body + trousers + belt,
                eyes=((70, 33, 7.5, 9.4), (56.2, 32, 9.3, 10.1)),
                mouth=(66, 51, 13), near=(41, 60), far=(70, 60), hips=(55, 107, 10),
                back=dorsal, lips=lip, length=34, arm=fin, legs=pants, leg_width=9,
                foot=fin, knee=5, pupil=.36)


def _tank():
    skin, ink = '#c49f8c', '#503542'
    vest, seam = '#eb5b35', '#6b211d'
    fin = '#778998'
    body = _cel(
        'M34 92 C26 64 35 15 54 14 C80 11 88 82 71 102 Q68 110 60 111 L46 110 '
        'Q38 105 34 92 Z', skin, ink,
        path('M34 92 C26 64 35 15 54 14 C37 33 40 71 44 91 Q46 105 64 108 L60 111 '
             'L46 110 Q38 105 34 92', '#a17a74')
        + line('M70 27 L72 33 M75 47 Q77 54 76 60 M69 101 L66 105', '#ffe1c1', 2.1)
        + path('M49 40 Q44 45 46 51 Q48 54 50 50 Q50 46 54 44', '#e2bba3', '#734944', 1.75))
    shirt = _cel(
        'M32 45 C41 45 48 69 61 69 Q74 69 79 49 Q86 76 76 98 Q56 104 31 97 Q26 72 32 45 Z',
        vest, seam,
        path('M32 45 Q35 46 40 51 C36 73 39 95 59 100 Q43 101 31 97 Q26 72 32 45',
             '#c53b28')
        + line('M35 51 Q51 76 63 72 Q72 72 78 60 M35 94 Q52 99 70 96', '#bc381e', 1.65)
        + line('M78 64 Q79 79 74 91 M73 94 L69 95', '#ffa477', 2.3))
    return Fish('108', skin, ink, body + shirt,
                eyes=((67.5, 19.5, 7.6, 9.1), (54.8, 19.5, 8, 10)),
                mouth=(64, 40, 13), near=(37, 57), far=(73, 58), hips=(56, 103, 8.4),
                lips='#ffe0c4', arm=fin, length=37, legs='#ae9790', leg_width=6, foot='#94a0a9',
                knee=2, step=1.02)


def _propeller():
    skin, ink = '#77df73', '#1d492e'
    pants, seam = '#37c6cc', '#134450'
    body = _cel(
        'M37 110 C28 97 25 64 37 55 C45 49 64 47 70 66 Q74 77 78 102 Q63 116 37 110 Z',
        skin, ink,
        path('M37 110 C28 97 25 64 37 55 L47 54 C34 65 34 88 47 111 Z', '#43b25b')
        + path('M45 111 Q42 95 56 85 Q65 80 74 84 L78 102 Q66 115 45 111 Z', '#cafa86')
        + line('M72 87 L75 100 L71 103', '#f4ffcd', 2)
        + path('M51 82 Q46 85 46 92 L49 93 Q50 87 54 85', '#66ca68', ink, 1.65))
    shorts = _cel(
        'M35 105 Q60 111 78 100 Q87 113 76 126 L75 128.5 L61 128 L62 124 L56 124 '
        'L53 128.5 L40 126 L44 120 Q37 114 35 105 Z', pants, seam,
        path('M35 105 L46 107 Q46 116 54 121 L51 128 L40 126 L44 120 Q37 114 35 105',
             '#199ca9')
        + line('M39 108 Q61 114 78 103 M62 124 L65 120 M56 124 L52 121 M44 120 L48 122',
               '#136678', 1.6)
        + line('M78 107 Q80 113 75 119 M72 123 L72 126 L67 125', '#a8fcf8', 2))
    button = turn(oval(0, 0, 2.8, 4.3, '#fffde8', seam, 1.5)
                  + line('M1 -1 L1 1', '#a9bec6', 1.4), -15, 0, 0)
    shorts += transform(button, 'translate(50 114)') + transform(button, 'translate(65 113)')
    cap = _cel(
        'M30 66 Q30 53 41 49 Q55 44 64 55 Q46 51 30 66 Z', '#fb5366', '#562034',
        path('M30 66 Q30 53 41 49 L41 56 Z', '#c23552')
        + line('M43 49 Q37 54 38 59 M43 49 Q55 50 56 54', '#84223f', 1.65)
        + line('M48 50 Q51 49 55 51', '#ffc2b3', 1.6))
    cap += line('M42 49 L39 44', '#442944', 2.1)
    rotor = _cel(
        'M-1 0 C-9 -4 -21 -4 -21 0 Q-18 4 -1 0 M1 0 Q16 -5 20 -1 Q21 3 1 0',
        '#ffe864', '#48332b',
        line('M-17 0 L-11 0 M10 -1 L16 -1', '#fffdb4', 1.7))
    rotor += oval(0, 0, 2.8, 2.8, '#daece9', '#422844', 1.7)
    cap += transform(rotor, 'translate(39 44) rotate(-17)')
    return Fish('109', skin, ink, body + shorts + cap,
                eyes=((64.5, 67, 7.4, 8.6), (50.4, 69, 8.5, 9.5)),
                mouth=(62, 82, 9), near=(39, 95), far=(69, 94), hips=(58, 121, 10),
                lips='#309e4e', fin='tiny', length=28, leg_width=5.1, knee=4, step=.74,
                arm='#9be574', pupil=.36)


def _violet():
    skin, ink = '#778234', '#323311'
    fin, highlight = '#c9d961', '#edfaaf'
    tee, seam = '#c6b8ee', '#3e326b'
    shorts = '#8371cc'
    back = _cel(
        'M43 20 C22 33 11 43 17 58 C22 70 5 78 25 93 Q37 98 45 71 Z', fin, '#4b5618',
        path('M43 20 C25 44 33 77 23 85 L25 93 Q37 98 45 71 Z', '#a6bd43')
        + line('M24 37 L36 32 M18 46 L34 40 M18 53 L34 48 M20 61 L33 57 M18 71 L33 65 '
               'M17 79 L34 72 M21 86 L34 81', '#869d31', 1.9)
        + line('M28 34 Q19 42 19 50 M21 70 Q19 74 20 78', highlight, 2))
    head = _cel(
        'M29 70 C29 36 42 9 56 9 C75 9 84 32 73 70 Q56 79 29 70 Z', skin, ink,
        path('M29 70 C29 36 42 9 56 9 Q37 19 40 58 Q42 67 51 73 Z', '#566327')
        + path('M47 73 Q54 45 77 47 Q77 57 73 70 Q64 74 47 73 Z', '#c8bb4e')
        + line('M54 13 Q60 11 66 16', '#bccc64', 2.2)
        + line('M73 55 L71 65', '#ffec85', 2.1)
        + line('M51 36 Q53 41 60 41 M55 47 Q49 51 51 57', '#424820', 1.9))
    top = _cel(
        'M29 66 C42 74 60 74 73 66 Q70 82 77 94 Q62 108 34 100 Q28 83 29 66 Z',
        tee, seam,
        path('M29 66 L42 71 C41 89 47 99 65 100 L56 102 L34 100 Q28 83 29 66',
             '#9984cf')
        + line('M33 71 Q49 79 70 71', '#ad98df', 1.6)
        + line('M68 76 Q68 85 72 92 L68 95', '#f8ebff', 2))
    bloomers = _cel(
        'M33 95 C49 104 70 98 76 89 C82 103 81 110 74 117 L73 124 L60 123 L61 119 '
        'L54 119 L53 123 L41 121 L43 116 Q36 111 33 95 Z', shorts, seam,
        path('M33 95 Q41 99 46 100 Q45 112 56 117 L53 123 L41 121 L43 116 Q36 111 33 95',
             '#6351ad')
        + line('M37 100 Q61 109 76 94 M61 119 L64 114 M54 119 L48 117 M43 116 L45 117',
               '#4b3b8b', 1.7)
        + line('M76 99 Q78 106 73 111 M70 117 L69 120 L65 120', '#bba6ff', 2.2))
    return Fish('110', skin, ink, head + top + bloomers,
                eyes=((75, 26, 7.3, 8.5), (61, 29, 9.6, 9.9)),
                mouth=(69, 48, 11), near=(36, 76), far=(66, 75), hips=(58, 115, 10),
                back=back, lips='#f34465', sleeve=tee,
                length=35, arm=fin, legs=fin, foot=fin, leg_width=5.7, knee=4.5, step=.92)


FISH = [_pleats(), _lime_tee(), _crop_top(), _tutu(), _slate(),
        _steve('107'), _steve('107B'), _steve('107C'), _tank(), _propeller(), _violet()]
