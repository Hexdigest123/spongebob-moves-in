"""The six surf and snack-bar drawings from the first two player references."""
from design import Fish, line, oval, path, tint


def floral(x, y, color, size=1):
    return (f'<g transform="translate({x} {y}) scale({size})">'
            +path('M0 -2C-6 -9 -9 -1 -3 0C-10 5 -4 9 0 3C3 10 9 5 4 1C11 -2 6 -8 2 -3Q2 -9 0 -7Z',color)
            +oval(0,0,1.8,1.8,'#fff37c')+'</g>')


def morty():
    ink='#352853'
    skin='#ada6df'
    dorsal=path('M56 19C14 26 15 74 40 95L53 82Z','#7976ad',ink,2.4)
    dorsal+=line('M32 36L41 40M26 48L36 51M25 61L39 61M29 73L39 70M35 83L45 79','#ad88b0',2.4)
    body=path('M37 99C36 83 32 67 33 49Q32 17 58 16C73 15 82 25 80 46L77 58'
              'C61 70 72 84 73 100Q54 111 37 99Z',skin,ink,2.5)
    body+=path('M38 97Q37 74 34 58Q31 31 50 21C38 38 44 61 46 75L47 100Z','#877ec2')
    body+=line('M41 38Q38 50 41 61M64 72Q64 81 67 86','#d5d3ff',2.1)
    body+=path('M35 99Q56 105 74 97L79 125L59 127L56 122L53 127L34 126Z','#ffe16b',ink,2.3)
    body+=path('M36 100L45 102L43 125L35 125Z','#edb239')
    body+=floral(47,113,'#fc9140',1.14)+floral(68,110,'#fa8235',.84)+floral(65,121,'#fa8235',.64)
    body+=path('M35 93Q52 99 72 92Q77 90 76 98Q56 106 34 99Q31 95 35 93Z','#ffde57',ink,2.1)
    body+=line('M37 95Q54 100 72 94','#fff490',1.4)
    body+=path('M35 26Q42 8 58 8Q74 9 80 26Q63 20 35 26Z','#438767','#172c2c',2.5)
    body+=path('M39 24Q44 13 55 10Q49 15 48 22Z','#28644a')
    body+=line('M58 10Q50 15 51 24M60 10Q67 14 67 24','#163b31',1.4)
    body+=oval(58,8,3,2,'#275e39','#1c2a2a',1.6)
    body+=path('M50 24Q80 17 99 30Q104 34 93 34Q70 31 50 24Z','#367653','#182b29',2.2)
    body+=line('M61 24Q81 22 96 30','#7fc792',1.8)
    return Fish('37B',skin,ink,body,((78,42,6.3,9),(62,39,9.3,10.6)),(68,56,11),
                (42,62),(68,64),(55,121,10),back=dorsal,lips='#8176ad',whites='#ffffc0',
                pupil=.32,arm='#7878a4',length=38,legs='#7777a2',foot='#7277a0',knee=8)


def scooter(blue):
    key='38A' if blue else '38'
    skin='#89ade0' if blue else '#bcaedf'
    ink='#233f62' if blue else '#3a3057'
    tail='#c1e2fc' if blue else '#dedcff'
    back=path('M53 16C15 9 6 32 13 53C16 65 29 82 41 85L47 61Z',tail,ink,2.3)
    back+=path('M42 20Q25 23 23 41Q20 57 39 80L43 77Z',tint(skin,-.06))
    back+=line('M20 24L39 30M14 35L33 39M14 46L31 50M18 57L34 60M24 68L38 71',tint(skin,-.06),1.7)
    back+=path('M45 75Q26 89 21 86Q24 96 33 102L16 116Q33 115 45 105Z',tail,ink,2.15)
    back+=line('M29 93L39 90M25 112L36 107',tint(skin,-.16),1.5)
    body=path('M33 95C26 77 17 47 37 21Q46 10 56 7C63 5 64 15 79 21Q91 26 83 35'
              'Q84 60 81 93L59 104Z',skin,ink,2.5)
    body+=path('M33 91Q16 46 41 19Q28 44 39 73Q42 88 47 94Z',tint(skin,-.22))
    body+=line('M40 23Q47 15 55 12M79 70Q79 80 76 88',tint(skin,.6),2.6)
    body+=line('M35 51Q38 59 45 61M34 56Q37 62 43 65M34 61L39 66',ink,1.55)
    body+=path('M33 90Q55 101 81 88L78 123L61 124L58 121L53 127L33 124Z','#73dda5',ink,2.3)
    body+=path('M35 94L43 97L40 124L34 123Z','#40ac85')
    body+=floral(47,108,'#fff462',1.15)+floral(68,111,'#fced58',1.26)
    body+=line('M36 94Q54 104 79 92M57 121L54 116M39 121L39 124M66 123L65 119',ink,1.45)
    detail=line('M47 25Q55 26 60 18Q63 26 78 24M52 17Q55 13 57 13',ink,2.2)
    return Fish(key,skin,ink,body,((72,29,8,7.6),(57,30,8.5,8.4)),(66,52,17),
                (40,68),(77,66),(56,119,11),back=back,detail=detail,
                lips='#81e6b1',expression='grin',pupil=.34,arm=tail,leg_width=8,legs=tail,foot=tail,
                length=34,knee=8,step=1.05)


def lou():
    ink='#19284b'
    back=path('M46 15Q30 26 31 69Q6 87 18 115L29 105L29 116L50 90Z','#185a9d',ink,2.5)
    back+=line('M34 38L43 39M33 48L42 49M33 58L40 59M24 81L37 78M19 93L32 88M19 101L28 98','#377dc0',2)
    body=path('M40 72Q36 52 40 33C43 15 54 11 66 16Q85 22 82 54Q82 68 75 78L79 121'
              'L56 127L32 120Q30 92 40 72Z','#ffa034',ink,2.5)
    body+=path('M56 67C51 49 57 28 67 26Q82 34 81 53Q81 69 73 77L58 75Z','#ffe4a3')
    body+=line('M71 30Q78 36 79 44','#fff4d5',2)
    body+=path('M38 23L25 14L43 5L49 7L59 17L48 27Z','#fffefc',ink,2.1)
    body+=line('M27 14L44 14L44 7M43 15L47 24','#a3acbb',1.9)
    body+=oval(69,47,1.5,1.8,ink)+oval(73,46,1.1,1.5,ink)
    body+=path('M41 64Q56 78 75 73L78 100L38 103L33 83Z','#d4e4ff',ink,2.1)
    body+=path('M49 73L75 76L78 98L82 119L48 123L44 96Z','#fffefd',ink,2.1)
    body+=line('M47 91L45 72L43 66M36 98L79 95M46 102L41 108','#47516a',2)
    body+=path('M56 83q-6 -1 -4 4l5 2l2 5l2 -6l6 -3l-5 -2l-1 -4Z M65 107q-8 1 -3 5l3 5l2 -6l6 -3l-6 -1Z','#f580ac')
    body+=oval(72,89,1.8,1.6,'#ef75ae')
    return Fish('39','#ff9e2e',ink,body,((78,35,5.8,9.4),(65,34,6.4,10)),(69,59,11),
                (41,76),(72,76),(55,116,8),back=back,lips='#6bc3f7',expression='smile',
                arm='#2472bd',sleeve='#d1e4ff',leg_width=7,knee=6,legs='#2074bd',foot='#155aa0')


def harold_body(ink, open_jaw):
    # Tuck the profile behind the throat when the jaws part.
    jaw='Q65 34 53 48Q56 60 74 61L74 63' if open_jaw else 'Q81 51 77 62'
    body=path(f'M30 99Q25 64 28 42C30 10 48 6 63 10Q82 13 84 38{jaw}Q68 65 70 86'
              'L74 105Q49 113 30 99Z','#52cecb',ink,2.5)
    body+=path('M31 83Q22 25 47 14Q32 34 43 67Z','#3ba2ae')
    body+=path('M51 51Q58 62 73 61L69 74L42 66Z','#a7f6d4')
    body+=line('M40 24Q46 12 60 13','#a0f7df',2.2)
    for x,y in [(38,35),(36,41),(42,39),(40,47)]:
        body+=oval(x,y,1.65,2.85,'#d34875')
    body+=path('M32 99Q28 107 41 118Q54 129 75 122Q83 118 73 95Z','#fa483b','#72212b',2.4)
    body+=line('M40 112L36 104L61 103','#ff9965',2)
    body+=path('M29 53Q36 51 38 62Q48 81 70 69L72 97Q49 94 27 106Q22 104 29 53Z','#fffefa',ink,2.4)
    body+=path('M30 62Q28 86 28 101L40 96L35 75Z','#c9dfed')
    body+=line('M36 91Q48 86 67 91M42 85Q50 86 55 89','#a3b8c2',1.5)
    return body


def harold():
    ink='#194554'
    back=path('M43 22Q20 45 15 75L37 55Z','#419dd2',ink,2)
    back+=line('M21 62Q27 48 36 42','#70c6e8',1.7)
    body=harold_body(ink,open_jaw=True)
    detail=line('M52 17Q58 17 63 12M70 11L78 14','#1e202f',2.8)
    return Fish('40','#59ceca',ink,body,((74,21,6,6.8),(60,21,8.5,7.7)),(67,47,16),
                (36,66),(67,69),(55,116,12),back=back,detail=detail,lips='#f1789b',
                expression='open',length=32,leg_width=6,knee=10,step=1.1)


def lime():
    ink='#42383f'
    back=path('M50 24Q15 36 31 72L42 76Z','#b7a5c5',ink,2.3)
    back+=line('M33 39L43 43M29 49L40 52M29 59L37 63','#785e89',1.45)
    body=path('M34 90Q46 74 38 48Q34 24 54 18C86 8 91 55 73 99Z','#a79c95',ink,2.3)
    body+=path('M37 89Q47 67 40 42Q37 28 51 22Q41 35 49 58L47 94Z','#817875')
    body+=path('M32 87Q50 99 75 88Q70 113 61 126L48 126L46 120Q44 124 31 122Q23 113 32 87Z',
               '#dcff27',ink,2.3)
    body+=path('M35 95q-9 11 0 16q5 1 4 -9Z M49 104Q41 98 42 110Q48 118 48 111Q56 123 61 112Q68 101 56 105Q53 96 49 104Z M64 94L71 92Q70 103 64 104Z M36 115L41 119L34 120Z','#4abf31')
    body+=line('M37 89L41 92M67 83Q75 74 77 55','#e4dada',1.9)
    return Fish('37A','#a79c95',ink,body,((77,17,7.6,10.8),(60,20,10.2,12.4)),
                (65,54,13),(43,66),(73,66),(48,118,10),back=back,
                whites='#fffbc0',pupil=.31,lips='#e9e9de',expression='smile',arm='#bab0cd',
                length=37,leg_width=5.1,knee=8)


FISH = [morty(), scooter(False), scooter(True), lou(), harold(), lime()]
