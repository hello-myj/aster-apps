"""Six new 16-bar tunes for the free-drive towns. See chart.py for notation."""
from chart import Section as S, Song


# 18. The muted horn plays the ferry's call. Steel pan answers with the run
# down E-D-C-G from the first bars of the coastal race.
FERRY = Song('汽笛冰淇淋', 98, -3, .113, (
    S('C6 Am7 Dm G13',
      '~g5 e1 d e4 . g|a4 C3 a1 e4 . c|f5 d1 c d3 f1 a4|~b3 a1 g4 d3 e1 f g',
      'flugel', 'calypso', 'laze skank',
      '.8 E3 D1 C g|.10 g3 a1 C|.10 C3 a1 f|.8 b4 g4', 'pan'),
    S('Em A7 Dm Gm:C9',
      'g3 b1 D5 b1 g e d|e4 C#3 a1 g6 e|'
      'f3 a1 C5 D1 C a f|. d3 f1 g Bb3 g1 e4',
      'pan', 'lounge', 'keys mute',
      '.8 b4 D4||.8 a4 f4|.8 e3 d1 c4', 'flugel'),
    S('FM Fm C/E:Am7 D7:G13',
      'a3 C1 E6 . D C|Ab4 f3 d1 ~C5 Ab1 f|'
      'g6 b C3 a1 g e|f#3 a1 C4 b3 g1 e4',
      'vibes', 'bossa', 'latin cloud'),
    S('C6 A7 Dm G13',
      '~g5 e1 d e4 g4|a3 g1 e C# ~E5 C#1 a|'
      'C3 a1 f e d4 . a|b4 D3 b1 g4 d e',
      'flugel', 'calypso', 'skank laze cloud',
      '.8 E3 D1 C g|.8 C#3 a1 g e|.8 d3 f1 a4|.8 b3 a1 g4', 'pan'),
))

# 19. The windmill turns in four falling arpeggios. The third phrase is
# carried by the accordion, last heard above the orange orchards.
WINDMILL = Song('风车小调', 92, 5, .054, (
    S('FM Em:A7 Dm G13',
      'a3 C1 E4 C3 a1 g e|g3 b1 D4 ~C#3 a1 e4|'
      'f3 e1 d4 a4 C a|b3 a1 g f .3 d1 e4',
      'nylon', 'bossa', 'mill cloud',
      '|.8 e3 g1 a4||.8 f3 d1 _b4', 'melodica'),
    S('CM Gm:C9 FM Fm',
      '. e3 g1 b C4 . g|d4 f Bb ~g4 . e|'
      'a3 C1 E5 C1 a g f|Ab4 . f d3 f1 Ab4',
      'felt', 'bossa', 'latin chimes'),
    S('Em Am7 Dm G7',
      'g4 b3 e1 ~D5 b1 g|C6 a g3 e1 c4|'
      'f4 a3 d1 C3 D1 E4|~D4 b g f3 d1 _b d',
      'melodica', 'midnight', 'mill strum',
      '.8 b4 e4||.8 f4 d4|.8 g3 f1 d4', 'nylon'),
    S('CM A/C# Dm Gm:C9',
      'g3 b1 D4 b3 g1 e c|a3 g1 e4 ~C#3 a1 g e|'
      'f3 a1 C4 D3 C1 a f|d4 f Bb g3 e1 c4',
      'nylon keys', 'bossa', 'mill cloud'),
))

# 20. Bars 1, 5 and 13 play the three "听山回信" whistle contours.
# Each maps 0/1/2 to the written e/a/C at the same relative height.
TEA = Song('水车泡茶', 88, -5, .30, (
    S('Am G/B C6 Em',
      'e4 C4 a4 e4|d6 . g3 a1 b4|g3 a1 C4 D6 g|b4 g4 e6 .',
      'whistle+', 'mist', 'wheel cloud',
      '|.8 d4 g4||.8 b3 g1 e4', 'koto'),
    S('Am7 FM Dm Gs:G7',
      'C4 e4 a4 C4|a6 . f4 e c|d3 f1 a4 C4 D C|'
      'a3 g1 d4 g6 .',
      'whistle+', 'midnight', 'wheel feltpad',
      '|.8 f3 a1 C4||.8 g3 d1 _b4', 'vibes'),
    S('F C/E Dm Es:E7',
      'f3 a1 C4 a3 f1 c4|e3 g1 C4 D3 C1 g4|'
      'a3 f1 d4 . a C D|b3 a1 e4 g#5 b1 e',
      'koto', 'mist', 'harp cloud',
      '|.8 C4 g4||.8 b4 g#4', 'whistle+'),
    S('Am Em FM Es:E7',
      'a4 e4 C4 a4|g6 . b4 g e|f3 g1 a4 C6 a|'
      'b4 a e ~g#6 .',
      'whistle+', 'midnight', 'wheel feltpad cloud',
      '.8 e4 a4||.8 a4 f4|.8 e3 b1 g# e', 'koto'),
))

# 21. The wiper figure returns in the keyboard, under a new funk melody.
DINER = Song('靠窗第二桌', 104, 3, .192, (
    S('Am9 D7 FM E7',
      '.3 e1 g* a* C3 a1 g e|f#3 e1 d* . a3 C1 a f#|'
      '.3 e1 a* C* E3 C1 a g|~g#4 b* . e3 g#1 b d',
      'clav', 'garage', 'laze mute',
      '.3 a1 C3 b1 .8||.3 a1 C3 E1 .8|.8 b3 g#1 e4', 'keys'),
    S('Dm G13 CM Bø:E7',
      '~a3 f1 e d C6 a|b3 g1 d f ~g4 . b|'
      'e3 g1 b D E3 D1 b g|f3 a1 D4 b3 g#1 e4',
      'flugel', 'lounge', 'keys mute',
      '|.8 b* . g* d*||.8 b* . g#* e*', 'clav'),
    S('Am7 Em FM Gs:G13',
      '. e3 g1 a C3 b1 g e|. d3 e1 g b4 . g|'
      'a3 C1 E6 . C a|g3 a1 C4 b3 g1 d4',
      'keys', 'garage', 'organ funk',
      '.8 C* . a* g*||.8 E* . C* a*|.8 g* . b* g*', 'clav'),
    S('CM A7 Dm Es:E7',
      '.3 e1 g* b* D3 b1 g e|a3 g1 e* . C#3 a1 g e|'
      'f3 a1 C* . D3 C1 a f|e3 a1 b* . g#3 b1 e4',
      'clav', 'breeze', 'laze mute cloud',
      '.8 e4 d4||.8 a4 f4|.8 e4 g#4', 'flugel'),
))

# 22. The gondola bell swings in groups of four. The vibraphone echoes
# the 3 + 3 + 2 subdivision of "雪线以北".
COCOA = Song('热可可慢车', 86, 2, .248, (
    S('FM Em:A7 Dm G13',
      'a3 C3 E C4 . a|b3 D3 g ~C#3 a1 g4|'
      'a3 f3 d C4 . f|g3 b3 D b4 . g',
      'vibes', 'midnight', 'feltpad cloud',
      '|.8 e3 g1 a4||.8 g3 e1 d4', 'flugel'),
    S('C6 Gm:C9 FM Fm',
      '~e6 g a3 g1 e d|d3 f1 g Bb e4 . g|'
      'a6 C E3 D1 C4|Ab3 f1 d4 C3 Ab1 f4',
      'flugel', 'midnight', 'laze harp',
      'g4 a4 C4 E4||f4 a4 C4 E4|.8 D4 C4', 'celesta'),
    S('Em Am7 Dm G7',
      'b3 g3 e D3 b3 g|C3 a3 e g4 . c|'
      'f3 a3 C D3 C3 a|b4 g4 d4 . _b',
      'felt', 'lounge', 'ice cloud'),
    S('CM A7 Dm:G7 C6:C9',
      'g3 b3 D E4 . D|C#3 a3 g e3 g1 a4|'
      'C3 a1 f d b3 a1 g f|e4 g a ~Bb4 g e',
      'vibes', 'midnight', 'feltpad strum',
      'e4 g4 b4 D4||.8 b4 g4|.8 e4 g4', 'celesta'),
))

# 23. Trace the postcard's six points: up, down, down, down, up.
# Their answer is the slower, wider horn call from "第一缕金".
STARMAP = Song('星图一毛钱', 90, -2, .075, (
    S('FM G13 C/E Am7',
      'a C4 a g e g4|b D4 b g d g4|'
      'g E4 D C g C4|e C4 a g e a4',
      'celesta', 'slow', 'orbit cloud',
      '~C6 a E4 . C|D6 b g4 . g|~E6 C g4 . e|a8 . e g a', 'flugel'),
    S('Dm Em FM Gs:G',
      'f6 a C4 . D|b4 D4 E6 g|'
      '~C6 a f3 a1 C4|D6 C b4 . g',
      'felt', 'half', 'orbit strings',
      '|.8 g b E4||.8 g b D4', 'celesta'),
    S('Am7 Em F G',
      'a4 C3 E1 ~G6 E|b4 D3 g1 E6 b|'
      'a4 C3 F1 E4 D C|~b6 g d4 . g',
      'flugel', 'slow', 'orbit cloud',
      'e C4 a g e a4||f C4 a g f a4|g D4 b g d g4', 'celesta'),
    S('Dm Em FM Gs:G7',
      'a D4 C a f a4|b E4 D b g b4|'
      'C F4 E C a C4|g D4 C b g b4',
      'celesta', 'slow', 'orbit feltpad cloud',
      'f6 . a4 C4|e6 . g4 b4|a6 . C4 E4|D6 . b4 g4', 'felt'),
))


TOWNS = (FERRY, WINDMILL, TEA, DINER, COCOA, STARMAP)
