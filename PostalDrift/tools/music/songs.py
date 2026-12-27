"""Original instrumental parts for Postal Drift, in track order."""
from chart import Section as S, Song

# 00. The first seven notes also play on the result screen.
MOTOR = 'C6 G/B Am7 Gm:C9 FM Em:A7 Dm Gs:G13'
HOOK = ('~g3 a1 C3 D1 E4 D C|b4 g3 e1 d4 . e|'
        'a3 g1 e3 g1 C4 b a|g4 . f g3 Bb1 A G|'
        '~A5 G1 E F3 E1 C a|g3 b1 D3 E1 C#4 a g|'
        'f3 a1 C3 D1 E D C a|g5 .1 a b3 a1 g d')
TITLE_B = 'Em A7 Dm G13 FM Fm C/E:Am7 Dm:G7'
SECOND = ('e3 g1 b4 ~D5 b1 g|a3 C#1 E6 D C# a|'
          'f4 a C D4 C a|b4 a g .3 e1 g a|'
          '~C6 a C3 D1 E4|D5 C1 Ab f4 . f|'
          'g3 a1 C D E3 D1 C a|d3 f1 a3 C1 b4 . d')

TITLE = Song('夏天挂上五挡', 136, 2, .04, (
    S(MOTOR, HOOK, 'guitar', 'breeze', 'keys funk cloud',
      '|.8 g* . b* D*||.8 d3 f1 g* .||.10 e* g* a*||.8 f* . d* b*', 'horn'),
    S(TITLE_B, SECOND, 'horn', 'breeze', 'up organ seq'),
    S('Am7 Em FM Gs:G7',
      'C4 e4 g3 a1 C4|b7 a1 g4 . e|f3 g1 a4 C3 D1 E4|F3 E1 D3 C1 b4 g* a*',
      'clean keys', 'half', 'cloud harp chimes'),
    S(MOTOR, HOOK, 'guitar horn-', 'breeze', 'keys funk strings',
      '.8 C3 b1 a g|.10 g b D|.8 E D C g|.6 d f3 g1 C4|'
      '.8 D3 C1 a f|.8 e3 g1 a4|.8 C a f e|.8 d3 g1 b* D*', 'horn'),
    S('FM Em:Am7 Dm Gs:G7',
      '~A6 G E3 D1 C a|g3 b1 D E ~G4 E D|F4 E D C3 a1 f d|g3 a1 b3 D1 G* . D* b*',
      'guitar horn~', 'breeze', 'brass keys cloud'),
))

SONGS = [TITLE]

# 01. Keys trade phrases with a muted guitar over a lazy swing.
SHOP = 'Dm G13 CM A7 Dm G13 Em:A7 Dm:G7'
SHOP_A = ('.3 e1 f3 a1 C5 a1 f|. g3 a1 b4 d4 e|'
          '.3 e1 g b D4 b g|~a4 e C# .3 e1 g a|'
          'C3 a1 f e d4 . c|_b3 d1 f3 a1 g4 e d|'
          'e3 g1 b D ~C#5 a1 g|f3 a1 C D b4 . a')
SHOP_B = 'FM Fm Em Am7 Bø E7 Am7 D7:G13'
GARAGE = Song('扳手与冰汽水', 96, -5, .24, (
    S(SHOP, SHOP_A, 'keys', 'lounge', 'funk cloud',
      '|.10 g3 e1 d|.8 e3 g1 d* .|.4 g* a* .8||.9 a1 b* d* _b*|.7 e1 g3 a1 e* .|.12 g a', 'mallet'),
    S(SHOP_B, 'a4 . c e3 f1 g a|Ab3 C1 D F Eb3 C1 Ab f|'
      'g4 b3 D1 E5 D1 b|C6 g a3 g1 e4|'
      'f3 d1 .1 a1 b3 a1 f d|e4 g#3 b1 ~D4 b g#|~a6 g e4 . c|d3 f#1 a C b3 a1 f e',
      'clean', 'midnight', 'laze chimes strum'),
    S(SHOP, SHOP_A, 'keys piano+', 'lounge', 'funk organ',
      '.8 a2* . f e|.8 _b d g4||.9 g1 e d _a|.8 f* . d c|.8 d* . f g||.10 d f a', 'clean'),
))

# 02. Sunlit steel pan and flute, with a skip on beat four.
SURF = 'C6 Em F6 G7 C/E Am7 Dm Gs:G'
SURF_A = ('~E3 D1 C g . a C g|b3 g1 e g .3 b1 g e|'
          'D3 C1 a f . a C a|b4 . g ~D4 b g|'
          'E3 D1 C g . g a b|C5 a1 g e4 . e|'
          'f3 a1 C D F3 E1 D C|~D6 b g4 . g')
SURF_B = 'FM C/E Dm Am7 F6 G7 Em:A7 Dm:G7'
BEACH = Song('海风八公里', 122, -3, .048, (
    S(SURF, SURF_A, 'pan', 'calypso', 'up keys',
      '|.8 g1 a1 b D4||.6 d3 g1 b4 .||.8 a3 b1 C4||.10 g a b', 'flute'),
    S(SURF_B, 'a3 C1 E6 . D C|g3 a1 C4 D3 E1 D C|'
      'f3 a1 C6 . a g|~e6 c e3 g1 a4|'
      'a3 C1 D5 C1 a f d|.3 g1 b4 D4 b g|'
      'E4 D b ~a3 g1 e4|d3 f1 a C b3 a1 g4',
      'flute', 'calypso', 'latin organ ice'),
    S('Am7 Em FM G7',
      'e3 g1 a4 C5 b1 a|g3 e1 . b ~D4 b g|f3 a1 C4 E5 D1 C|b3 g1 d b g4 . d',
      'mallet pan-', 'half', 'cloud harp'),
    S(SURF, SURF_A, 'pan flute-', 'calypso', 'up keys cloud',
      '.8 e* . a b|.8 g* . e* g*|.8 f* . C* a*|.8 g* . b* g*|'
      '.8 g* . a b|.8 e* . c e|.8 d f a4|.8 g3 f1 d* g*', 'horn'),
    S('F6 G7 Em:Am7 Dm:G7',
      '~D5 C1 a f3 a1 C4|b3 D1 G4 . D g b|E4 D b C4 a e|f3 a1 C D G4 . D',
      'pan clean-', 'calypso', 'keys brass up'),
))

# 03. Syncopated nylon, accordion and the return of the pan.
ORANGE = 'FM Em:A7 Dm G13 Em Am7 Dm G13:C9'
ORANGE_A = ('~a3 C1 E D C3 a1 g f|e4 g b a3 g1 e c#|'
            'd3 e1 f a C4 . a|b3 a1 g f d4 . _b|'
            'e3 g1 b D E5 D1 b|C4 a e c3 e1 a g|'
            'f3 a1 C D E4 D C|b3 g1 a b ~Bb4 g e')
ORANGE_B = 'BbM F/A Fm C/G D7 G13 Em:A7 Dm:G7'
ORCHARD = Song('橘色后视镜', 115, 5, .073, (
    S(ORANGE, ORANGE_A, 'accordion', 'bossa', 'latin cloud',
      '.10 e3 g1 a|.8 e4 c#* .|.8 f4 e d|.8 g3 a1 b g|'
      '.8 b* . g* e*|.8 e3 c1 _a* .||.8 d3 e1 g* c*', 'mallet'),
    S(ORANGE_B, 'f4 d f a3 Bb1 C4|a3 g1 f d c4 . a|'
      'Ab3 C1 D C ~f6 d|e4 . g C3 b1 g e|'
      '~f#3 a1 C E D4 . C|b3 g1 a f g4 . g|'
      'b3 D1 E G ~E4 C# a|f3 a1 C D b3 a1 g4',
      'nylon keys', 'bossa', 'laze chimes'),
    S(ORANGE, ORANGE_A, 'accordion clean-', 'salsa', 'latin keys strings'),
    S('FM Fm Em:Am7 Dm:G7',
      'a3 C1 E4 F3 E1 C4|Ab3 f1 d4 Ab3 C1 D4|E3 D1 b g ~a3 g1 e c|d3 f1 a C b3 a1 g d',
      'clean pan', 'bossa', 'latin organ'),
))

# 04. Swung sixteenths approximate a 12/8 feel. Listen for the koto's reply.
CEDAR = 'Am Em/B C6 Am/G F G Am Es:E7'
CEDAR_A = ('~e4 . a C4 a g|b5 a1 g e6 .|'
           'g4 . C ~D4 C g|a8 . g e c|'
           'f4 . a C4 a f|g3 a1 b4 D6 g|'
           '~C5 a1 g e4 g a|b6 a g#4 . e')
FOREST = Song('杉间回声', 108, -5, .32, (
    S(CEDAR, CEDAR_A, 'flute', 'mist', 'plucks cloud',
      '|.8 g4 e* _b*||.8 e3 c1 _a4||.10 b3 a1 g||.8 e3 b1 g# e', 'koto'),
    S('Dm Am C/E G F Dm Bø Es:E7',
      'a3 C1 D4 f3 a1 D4|C4 . a e4 . c|g3 a1 C4 E3 D1 C g|b8 . g d _b|'
      'f3 a1 C4 F3 E1 C a|D4 . C a3 f1 d4|f3 a1 b4 ~D4 b a|b3 e1 a4 g#3 b1 D g#',
      'koto clean-', 'lift', 'harp strings chimes'),
    S(CEDAR, CEDAR_A, 'flute strings-', 'mist', 'plucks cloud bow',
      'a3 C1 E6 . C a|b3 g1 e6 . g b|C3 D1 E4 . D C g|e3 g1 a8 g e|'
      'a3 C1 F6 . E C|b3 D1 G6 . D b|a3 C1 E6 . D C|b3 a1 g#3 e1 b3 g#1 e4', 'koto'),
))

SONGS += [GARAGE, BEACH, ORCHARD, FOREST]

# 05. Two-step swing and a delayed electric-piano answer.
RAIN = 'Am9 Em FM Em:E7 Am7 Em Dm Es:E7'
RAIN_A = ('.3 a1 C3 b1 g a . c|e4 . g b3 D1 b g|'
          '.3 a1 C3 E1 . C a g|b4 g e g#4 . b|'
          '.3 a1 C3 b1 ~E3 D1 C a|b4 . g D4 b g|'
          'f3 a1 C3 D1 E D C a|b4 a e ~g#4 . e')
RAIN_B = 'Dm Em FM Am7:G13 Dm Em Bø Es:E7'
NEON = Song('雨刷摇摆', 126, 3, .244, (
    S(RAIN, RAIN_A, 'pulse', 'garage', 'laze seq',
      '.8 e3 c1 _a4||.8 f3 a1 C4||.8 e3 g1 a4||.9 d1 f* a* C*|.8 g#3 b1 e4', 'keys'),
    S(RAIN_B, '~a4 C3 D1 ~F6 D|E3 D1 b4 g3 b1 D4|'
      'C3 a1 g4 . e f g|~a3 C1 E D b4 g e|'
      'f3 e1 d4 a3 C1 E4|D3 b1 g4 . d e g|'
      'a3 b1 D4 F4 D b|~e5 a1 b ~g#3 b1 D b',
      'reed', 'garage', 'funk cloud keys'),
    S('Am7 G/B C6 Dm FM Em Dm E7',
      'a6 C4 . g e|d4 . g b4 d4|.4 g3 a1 C5 a1 g|f3 e1 d4 . f a C|'
      'a4 . C E6 C|b3 g1 d4 .4 g b|C3 a1 f4 e3 d1 f a|~g#4 b D E3 D1 b g#',
      'keys bell+', 'half', 'cloud harp'),
    S(RAIN, RAIN_A, 'pulse reed-', 'garage', 'laze seq strings',
      '|.8 b D E4||.8 b3 e1 g#4||.8 g b D4|.6 a3 f1 d4 .|.8 E3 D1 b4', 'arp'),
))

# 06. The bell part sits above the wind-like strings, alternating 3+3+2.
FROST = 'Am FM C6 G/B Am7 F Dm Gs:G'
FROST_A = ('E3 C3 a E3 C3 a|F3 E3 C a4 . g|'
           '~D3 C3 g E3 D3 C|b6 g d4 . b|'
           '~E3 D3 C g3 a3 C|F3 E3 C a4 . C|'
           'D3 C3 a f3 a3 C|D5 C1 b g4 . g')
FROST_B = 'Dm Am7 FM C/E Dm Em FM Es:E7'
SNOW = Song('雪线以北', 110, 2, .013, (
    S(FROST, FROST_A, 'bell', 'snow', 'ice cloud',
      '|.6 f4 a4 C||.8 g3 d1 _b4||.8 f4 e4||.8 d4 g4', 'strings'),
    S(FROST_B, '~f4 a C E3 D1 C4|C3 a3 e g6 .|'
      'a3 g1 f4 C4 E4|D4 C g e4 . e|'
      'f4 a C ~D6 E|g3 b3 D E3 D3 b|'
      '~C5 a1 g f4 . a|b4 a b ~g#4 e4',
      'strings flute', 'lift', 'piano chimes'),
    S('FM G Am7 Em',
      'f3 a3 C E3 C3 a|b3 D3 G D3 b3 g|a3 C3 E G3 E3 C|b3 D3 G E D b g',
      'mallet bell', 'half', 'cloud seq'),
    S(FROST, FROST_A, 'flute bell', 'snow', 'ice cloud bow',
      'e6 a3 g1 e4 .|f6 a3 C1 E4 .|g6 e3 d1 c4 .|d6 g4 b4 .|'
      'e6 g3 a1 C4 .|a6 f4 e4 .|d6 f3 a1 C4 .|b6 g4 d4 .', 'keys'),
))

# 07. Broad horn call, sunrise strings, and a bright octave ostinato.
SKY = 'F G C/E Am7 Dm Em F Gs:G'
SKY_A = ('~C6 a E5 D1 C|D4 g b ~G6 D|'
         'E6 C g3 a1 C4|a8 . e g a|'
         'f4 a C ~D6 a|b4 D E G4 E D|'
         '~C5 a1 g a4 C4|D6 C b4 . g')
SKY_B = 'C6 Em/B Am7 Gm:C9 FM C/E Dm G13'
SUNRISE = Song('第一缕金', 118, -2, .012, (
    S(SKY, SKY_A, 'horn', 'horizon', 'bow cloud seq'),
    S(SKY_B, '~E5 D1 C g3 a1 C4|b3 g1 d4 g3 b1 D4|'
      'C6 E G3 E1 D C|~Bb5 g1 f g4 e4|'
      'a3 C1 F6 . E C|g3 C1 E6 . D C|'
      'a3 f1 d f a3 C1 D4|b4 g d g3 a1 b4',
      'saw flute-', 'horizon', 'strings club seq'),
    S('Dm C/E FM G Am Em F Gs:G',
      'f6 . a3 C1 D4|g6 . C3 b1 g4|~a6 C E6 C|D4 b g d4 . g|'
      'e3 g1 a4 C4 E4|g3 b1 D4 E4 G4|a3 C1 F4 E4 C4|D3 C1 b4 g3 a1 b D',
      'piano cello-', 'lift', 'harp strings'),
    S(SKY, SKY_A, 'saw horn-', 'horizon', 'bow cloud rpm',
      'a3 C1 F4 . C a f|g3 b1 D4 . b g d|e3 g1 C4 . b a g|a3 C1 E4 . C a e|'
      'd3 f1 a4 . D C a|e3 g1 b4 . D b g|f3 a1 C4 E4 F4|G3 F1 D4 b4 g4', 'horn'),
))

SONGS += [NEON, SNOW, SUNRISE]

# 08. A pop-punk answer to the steel pan descent from track 02.
WAVE = 'C G Am F C G F G'
WAVE_A = ('~E3 D1 C g E3 D1 C g|b4 D4 ~G6 D|'
          'E3 D1 C a E3 D1 C a|F5 E1 C a4 C4|'
          'G3 E1 D C g3 C1 D E|~D4 b g b4 D4|'
          'F3 E1 C a F3 E1 C a|G6 D b3 a1 g4')
WAVE_B = 'Am C F G Am C Fm Gs:G'
CREST = Song('浪尖超车', 158, 2, .018, (
    S('C G Am F', 'g* g* C4 g* g* E4|g* g* D4 ~G4 D b|'
      'a* a* C4 E3 D1 C a|F3 E1 C4 a3 C1 F4', 'horn guitar-', 'punk', 'drive'),
    S(WAVE, WAVE_A, 'guitar', 'punk', 'rock organ',
      '|.8 g* . b D||.8 f* . a C||.8 d* . D b||.8 g b D4', 'horn'),
    S(WAVE_B, 'a4 . e g3 a1 C4|E4 C g E3 D1 C g|'
      '~a6 f C4 a f|g4 b4 D4 . b|'
      'a3 g1 e4 C3 b1 a4|g3 a1 C D E4 D C|'
      'Ab4 f C D3 C1 Ab4|G3 F1 D4 b3 g1 b D',
      'reed horn-', 'breeze', 'funk brass keys'),
    S('Dm F Am Am G Dm F G',
      'd3 f1 a C D6 a|C3 a1 g f ~a4 . f|'
      'e6 g a4 . c|e3 g1 a b C4 E4|'
      'D6 b g4 . g|f4 d f a3 C1 D4|'
      '~F6 E C3 a1 C4|D3 C1 b g b3 D1 G4',
      'clean pulse', 'half', 'cloud seq bow'),
    S(WAVE, WAVE_A, 'guitar horn-', 'punk', 'rock strings',
      '.8 g a C4|.8 b D G4|.8 a C E4|.8 C a f4|'
      '.8 g3 C1 E4|.8 b3 D1 G4|.8 f3 a1 C4|.8 b3 D1 G4', 'pan'),
    S('F G Am G', 'F4 a4 C3 a1 f4|~G4 b4 D3 b1 g4|'
      'E3 D1 C a E3 D1 C a|D3 b1 g d g* b* D* G*', 'horn guitar', 'punk', 'drive brass'),
))

# 09. The orchard's rising third turns into a minor-key horn section.
SUGAR = 'Am E7 Am C9 Dm G7 C6 Bø:E7'
SUGAR_A = ('. a3 C1 E1 D1 C3 a1 g e|g#4* . b* ~D3 b1 g# e|'
           '. a3 C1 E1 D1 E3 C1 a e|Bb4* . g* e3 g1 Bb C|'
           'D3 a1 f D C3 a1 f d|b3 g1 f d ~b4 . g|'
           '. g3 a1 C1 D1 E4 D C|b3 a1 f d ~e3 g#1 b D')
CANDY = Song('蜜糖急转', 146, 5, .047, (
    S(SUGAR, SUGAR_A, 'horn', 'salsa', 'mon up',
      '|.4 e* g#* .4 b4||.4 g* e* .4 c4||.4 g* d* .4 _b4||.6 d3 b1 g#4 .', 'accordion'),
    S('Dm Am7 Dm Am7 FM G7 Bø E7',
      '~F5 E1 D a3 C1 D4|E3 D1 C a E4 . C|'
      'D3 E1 F4 . C a f|e3 g1 a4 C3 a1 g e|'
      'a6 C F3 E1 C a|b3 D1 G6 D4 b|'
      'f3 a1 b4 D4 b a|g#3 b1 D4 ~E6 b',
      'accordion', 'salsa', 'latin keys brass'),
    S('F G Am C Dm G7 Am E7',
      'f3 a1 C4 . C* a* f*|g3 b1 D4 . D* b* g*|'
      'a3 C1 E D C3 a1 g e|g3 C1 D E ~G6 E|'
      'F4 . D a3 f1 d4|g4 . b D3 b1 g d|'
      'a4 e g C3 a1 e4|b3 g#1 e d ~e3 g#1 b D',
      'piano pan', 'calypso', 'up organ'),
    S(SUGAR, SUGAR_A, 'horn guitar-', 'salsa', 'mon latin strings'),
    S('Dm G7 Bø E7',
      '~F4 . D F4 D a|G4 . D b3 g1 d b|'
      'f3 a1 b D ~F4 D b|e* g#* b* D* ~E4 b* g#*',
      'horn accordion-', 'salsa', 'mon brass'),
))

# 10. The same five tones as the forest, but with the off-beats pushed hard.
MIST = 'Am G F E7 Am G Dm Es:E7'
MIST_A = ('~e4 . a C3 a1 g e|d3 g1 b4 d3 g1 b4|'
          'f4 . a C3 a1 f c|b3 g#1 e4 ~D4 b g#|'
          'e4 . a C3 D1 E4|D3 b1 g4 d3 g1 b4|'
          'a3 f1 d4 D3 a1 f4|b4 a e g#3 b1 D b')
THICKET = Song('穿林破雾', 158, -5, .294, (
    S('Am Am F E7', 'a* . e* a* C4 a4|a* . e* a* E3 D1 C a|'
      'f3 a1 C3 a1 f3 a1 C4|b3 g#1 e4 ~b4 g#4', 'koto guitar-', 'dojo', 'bow'),
    S(MIST, MIST_A, 'guitar koto', 'dojo', 'plucks strings'),
    S('F G Em Am F G Bø E7',
      '~C6 a C3 E1 F4|D4 b g ~G4 D b|'
      'g6 b E4 b g|a8 . g a C|'
      '~F6 E D3 C1 a4|D4 b g d3 g1 b4|'
      'f3 a1 b D F3 D1 b4|e4 ~g#4 b3 D1 E4',
      'flute strings-', 'mist', 'harp cloud ice',
      '|.8 b3 g1 d _b||.8 e3 a1 C4||.8 d3 g1 b4||.8 e3 g#1 b4', 'koto'),
    S('Dm Am G Am Dm FM Bø Es:E7',
      'd3 f1 a4 d3 a1 D4|e3 a1 C4 a3 C1 E4|'
      'g3 b1 D4 b3 D1 G4|~E4 C a e4 . c|'
      'd3 f1 a3 f1 ~D4 a4|f3 a1 C3 a1 ~F4 C4|'
      'f3 a1 b3 a1 D3 b1 F4|b3 a1 e4 ~g#3 b1 D E',
      'koto horn-', 'dojo', 'punch plucks'),
    S(MIST, MIST_A, 'guitar flute+', 'dojo', 'bow plucks cloud',
      '.8 a3 g1 e4|.8 b3 g1 d4|.8 a3 f1 c4|.8 b3 g#1 e4|'
      '.8 C3 a1 e4|.8 b3 g1 d4|.8 a3 f1 d4|.8 g#3 b1 E4', 'horn'),
))

SONGS += [CREST, CANDY, THICKET]

# 11. The wipers' syncopation accelerated to drum and bass.
NIGHT = 'Am Em F E7 Am C F Dm:E7'
NIGHT_A = ('.3 a1 C3 b1 e* . e* g*|.3 b1 D3 b1 ~G4 E D|'
           '.3 a1 C3 E1 f* . f* a*|~g#4 b D E3 D1 b g#|'
           '.3 a1 C3 b1 E3 D1 C a|g3 e1 g C E3 D1 C g|'
           'a3 g1 f a C4 E4|F4 D a ~g#3 b1 D b')
NIGHT_B = 'F G Am C Dm Em F Es:E7'
BLACKTOP = Song('霓虹逆流', 172, 3, .09, (
    S('Am Am F E7',
      'a* . e* a* .3 C1 E4|a* . e* a* C4 E* .|'
      'f* . c* f* .3 a1 C4|b3 g#1 e4 b* . E4', 'pulse', 'breaks', 'punch bits'),
    S(NIGHT, NIGHT_A, 'saw', 'breaks', 'keys rpm',
      'a3 e1 .4 C* . a* .|b3 g1 .4 g* . b* .|a3 f1 .4 a* . C* .|.8 e* . g#* b*|'
      'a3 e1 .4 C* . a* .|g3 e1 .4 g* . C* .|a3 f1 .4 C* . a* .|.8 e* . g#* b*', 'horn'),
    S(NIGHT_B, 'a3 C1 F4 E4 C a|b3 D1 G4 D3 b1 g4|'
      '~E6 D C3 a1 e4|g3 C1 E6 D4 C|'
      'f3 a1 D6 C4 a|g3 b1 E6 D4 b|'
      '~F4 E C a4 f4|e3 a1 b4 ~g#3 b1 E4',
      'guitar pulse-', 'breaks', 'strings off'),
    S('Dm Em FM Am7 G F Bø E7',
      'f6 . C3 a1 f4|e6 . b3 g1 e4|'
      '~a4 e f C6 a|e4 g a C4 . a|'
      'g4 . D ~G4 D b|a4 . C F4 E C|'
      'b3 d1 f a b3 D1 F4|g#3 e1 b4 E3 D1 b g#',
      'keys bell+', 'half', 'cloud seq'),
    S(NIGHT, NIGHT_A, 'saw pulse-', 'breaks', 'rpm brass strings'),
    S('Am C F Es:E7', 'a3 e1 a C E4 . C|g3 e1 g C ~G4 . E|'
      'a3 C1 E F C3 a1 f c|b* a* e* b* ~g#3 b1 E4',
      'horn guitar', 'breaks', 'off rpm'),
))

# 12. The bell figure from track 06, now doubled by octave bass.
ICE = 'Am F C G Am F Dm E7'
ICE_A = ('E3 C3 a E3 C3 a|F3 E3 C ~A4 G F|'
         'G3 E3 C E3 D3 C|D6 b g3 a1 b4|'
         'E3 C3 a E3 D3 C|F3 E3 C a3 C1 F4|'
         'D3 C3 a F3 D3 a|b4 e g# ~D3 b1 g# e')
GLACIER = Song('冰上火花', 146, -3, .01, (
    S('Am F Dm E7', 'a3 C3 E ~A4 E C|F3 E3 C a3 C1 F4|'
      'f3 a3 C D3 C3 a|~g#6 b D3 b1 g# e',
      'bell saw-', 'wave', 'off rpm'),
    S(ICE, ICE_A, 'guitar bell', 'wave', 'strings drive'),
    S('Dm Am7 G C Dm F G Es:E7',
      '~F6 E D4 C a|e4 a C E3 C1 a4|'
      '~D6 C b4 a g|E4 C g e3 g1 C4|'
      'D4 a f d3 f1 a4|C4 a f c3 f1 a4|'
      'b3 D1 G4 F3 D1 b4|~e4 a b g#3 b1 E4',
      'saw horn-', 'horizon', 'rpm cloud club'),
    S('F G Am Em F Dm Bø E7',
      'C3 a3 f c3 f3 a|b3 g3 d g3 b3 D|'
      'E6 C a3 C1 E4|~G4 E D b4 g4|'
      'a3 C3 F E3 C3 a|f3 a3 D F3 D3 a|'
      'f3 a3 b D3 b3 a|g#3 b3 D ~E4 D b',
      'piano bell', 'half', 'bow cloud ice'),
    S(ICE, ICE_A, 'saw guitar-', 'wave', 'drive strings ice',
      'a3 C3 E .4 a4|f3 a3 C .4 F4|g3 C3 E .4 g4|g3 b3 D .4 G4|'
      'a3 C3 E .4 a4|f3 a3 C .4 F4|d3 f3 a .4 D4|e3 g#3 b .4 E4', 'bell'),
))

# 13. The horn from the summit and the main title take turns in D.
CHASE = 'F G C Am F G Am G'
CHASE_A = ('~C3 C1 a4 E3 D1 C a|D3 D1 b4 ~G4 D b|'
           'E3 D1 C g ~C4 E4|a6 e g3 a1 C4|'
           'F3 E1 C a F3 E1 C a|D3 C1 b g D3 C1 b g|'
           'E3 D1 C a C3 a1 e4|g3 b1 D4 G4 D b')
FINALE = Song('追上朝阳', 166, 2, .02, (
    S('F G Am G', '~C6 a E4 C a|~D6 b G4 D b|'
      'E4 a* C* E3 D1 C a|D3 C1 b g b* D* G4', 'horn saw-', 'euro', 'bow rpm'),
    S(CHASE, CHASE_A, 'saw', 'euro', 'off drive seq',
      '|.8 g3 b1 D4||.8 e3 a1 C4||.8 g3 b1 D4||.8 D3 b1 g4', 'horn'),
    S('Am F C G Am F Dm Es:E7',
      'e3 g1 a b C3 D1 E4|~A6 G F3 E1 C4|'
      'g3 a1 C D E3 D1 C4|~G6 D b3 a1 g4|'
      'E3 D1 C a ~E4 C4|F3 E1 C a ~F4 C4|'
      'f3 a1 D4 F3 E1 D a|b4 e a ~g#3 b1 E4',
      'guitar saw-', 'punk', 'rock strings'),
    S('Dm Em F G Am Em F Gs:G',
      'f6 a D6 C|b6 g E6 D|'
      '~C6 a F4 E C|D6 b g4 . g|'
      'a3 b1 C4 E4 D C|b3 g1 b4 D4 E G|'
      'F3 E1 C a F4 E C|D3 C1 b4 g3 a1 b D',
      'flute piano', 'half', 'cloud seq bow'),
    S(MOTOR, HOOK, 'guitar horn-', 'euro', 'off rpm strings'),
    S(CHASE, CHASE_A, 'saw guitar-', 'euro', 'drive bow rpm',
      'a3 C1 F4 . C a f|g3 b1 D4 . b g d|e3 g1 C4 . b a g|a3 C1 E4 . C a e|'
      'f3 a1 C4 E4 F4|g3 b1 D4 G4 D4|a3 C1 E4 . C a e|g3 b1 D4 b4 g4', 'horn'),
))

SONGS += [BLACKTOP, GLACIER, FINALE]

# 14. A quiet two-hand piano introduction gives way to a cello melody.
PAPER = 'CM G/B Am7 Em FM C/E Dm Gs:G'
PAPER_A = ('. g3 a1 C4 e4 .|d6 . g4 b4|'
           'a3 g1 e4 C6 a|g8 . e d _b|'
           'c4 f a C6 E|D3 C1 g4 e6 .|'
           'd4 f a C3 D1 E4|D6 C b4 . g')
LETTER = Song('信纸的温度', 78, 0, .035, (
    S(PAPER, PAPER_A, 'piano', 'solo', 'harp cloud',
      '|.8 g3 d1 _b4||.8 b4 g4||.8 e4 c4||.8 _b4 d4', 'bell'),
    S('F C/E Dm Am7 Fm C/G Dm G7',
      'a6 g f4 . a|g4 e g ~C6 g|'
      'f6 d a4 C4|e6 g a4 . e|'
      'f4 Ab C ~D6 C|g4 e c g4 C4|'
      'a3 f1 d4 e3 f1 a C|b6 g d4 . g',
      'cello-', 'still', 'piano cloud',
      '.8 C4 F4||.8 D4 a4||.8 C4 D4||.8 f4 E4|.8 D4 b4', 'piano'),
    S('FM G13 C6 C6', 'a6 C E5 D1 C|b4 g d e3 g1 b4|'
      'C6 g e4 . d|c10 .6', 'piano bell', 'solo', 'harp strings'),
))

# 15. Two pulse channels and a square bass. Last four bars recall the stamp jingle.
RUN = 'C G Am Em F C Dm G'
RUN_A = ('g1 a1 C D E G3 E1 D C|b1 C1 D b g d3 g1 b D|'
         'a1 b1 C E G E3 D1 C a|g1 a1 b D E ~G4 D b|'
         'a1 b1 C a f a3 C1 E F|E1 D1 C g e g3 a1 C E|'
         'D3 C1 a f d3 f1 a C|b3 a1 g d g* b* D* G*')
FREEWAY = Song('下一公里', 154, -5, 0, (
    S(RUN, RUN_A, 'chip', 'chip', 'bits stabs'),
    S('Am F G C Am F Dm E7',
      '~E4 C a g3 a1 C4|F4 C a f3 a1 C4|'
      '~G4 D b g3 b1 D4|E3 D1 C g C4 E4|'
      'a1 b1 C D E G4 E C|f1 g1 a b C F4 E C|'
      'D3 C1 a f D3 C1 a f|e1 g#1 b D E D3 b1 g#4',
      'pulse chip-', 'chip', 'off rpm'),
    S('F G Em Am Dm C/E F G',
      'a3 C1 F4 . C a f|b3 D1 G4 . D b g|'
      'e3 g1 b4 . D g b|a3 C1 E4 . C a g|'
      'f3 a1 D4 C3 a1 f4|g3 C1 E4 D3 C1 g4|'
      'a3 C1 F4 E3 D1 C4|b3 D1 G4 D3 b1 g4',
      'mallet pulse', 'half', 'bits cloud'),
    S(RUN, RUN_A, 'chip guitar-', 'chip', 'bits brass',
      '|.8 g* . b D||.8 b* . g e||.8 C* . g e||.8 g b D4', 'pulse'),
    S('F G Em:Am Dm:G7', 'a* C* F4 C3 a1 f4|b* D* G4 D3 b1 g4|'
      'g3 a1 C3 D1 E4 D C|f1 a1 C D F D1 b1 g b D', 'chip pulse-', 'chip', 'bits stabs'),
))

# 16. Warm reed solo over a behind-the-beat garage trio.
LATE = 'FM E7 Am9 D7 Dm G13 CM Gm:C9'
LATE_A = ('.3 e1 f a C3 E1 D C|b4 . g# ~D3 b1 g# e|'
          'a5 g1 e C3 b1 a g|f#4 . a C4 . e|'
          'f3 e1 d4 a3 C1 E4|D5 b1 g f4 . d|'
          '~e6 g b3 a1 g e|d3 f1 g Bb ~g4 . e')
NIGHT_RIDE = Song('夜半兜风', 88, 3, .29, (
    S(LATE, LATE_A, 'reed', 'midnight', 'laze funk'),
    S('BbM F/A AbM G13 Em:A7 Dm:G7 CM Gm:C9',
      'd3 f1 a4 Bb3 a1 f d|c6 f a3 g1 f c|'
      'Eb3 g1 Ab C Eb4 . C|b3 a1 g4 . d e g|'
      'b3 g1 e g ~a3 C#1 E4|f3 a1 C D b4 g f|'
      'e3 g1 b C E4 . D|d3 f1 g Bb C4 Bb g',
      'keys clean', 'lounge', 'cloud strum',
      '|.8 c3 f1 a4||.8 d3 f1 g4||.8 f3 g1 d4||.8 e3 g1 Bb4', 'reed'),
    S(LATE, LATE_A, 'reed keys-', 'midnight', 'laze cloud',
      '.8 a3 c1 f4|.8 g#3 e1 _b4|.8 e3 c1 _a4|.8 a3 f#1 d4|'
      '.8 d4 f4|.8 _b4 d4|.8 g4 e4|.8 e4 g4', 'clean'),
))

# 17. A gentler time feel for the same paper route.
FAREWELL = Song('寄往明天', 86, 2, .056, (
    S(MOTOR, HOOK, 'piano', 'still', 'harp cloud',
      '|.8 d4 _b4||.8 d4 e4||.8 c#4 e4||.8 d4 _b4', 'cello'),
    S('FM G13 Em Am7 Dm C/E Fm Gs:G',
      '~a6 C E3 D1 C a|b6 g D4 . g|'
      'b4 g d E3 D1 b g|a6 e C4 a4|'
      'f4 a C D3 E1 F4|E6 C g4 e4|'
      'Ab4 C4 D4 C f|~g6 a b4 . g',
      'flute strings-', 'slow', 'piano strings'),
    S('C6 G/B Am7 Em F G13',
      'g3 a1 C3 D1 E4 D C|b4 g3 e1 d4 . e|'
      'a3 g1 e3 g1 C4 b a|g6 b E4 D C|'
      '~a4 C4 F4 E C|b4 g a D3 b1 g4',
      'piano bell', 'slow', 'strum strings',
      'e6 g a4 g e|d6 _b g4 d4|c4 e g a4 g e|e8 . g b g|'
      'f6 a C4 a f|g6 f d4 _b4', 'cello-'),
    S('C6 C', 'C6 g e4 d4|c12 .4', 'piano bell', 'solo', 'cloud',
      'e6 d c4 _g4|c10 .6', 'cello-'),
))

SONGS += [LETTER, FREEWAY, NIGHT_RIDE, FAREWELL]
