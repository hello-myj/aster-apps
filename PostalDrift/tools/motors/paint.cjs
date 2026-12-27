'use strict'
const paints = [
  // Base, longitudinal stripes, mirrors/trim, secondary decal.
  [['mint','pearl','scarlet','teal'],['peach','pearl','wine','rose'],
   ['midnight','gold','gold','cyan'],['cobalt','ice','lemon','violet']],
  [['scarlet','pearl','wine','lemon'],['lemon','midnight','cobalt','orange'],
   ['pearl','scarlet','scarlet','mint'],['midnight','cyan','teal','violet']],
  [['lemon','orange','teal','pearl'],['mint','pearl','scarlet','teal'],
   ['scarlet','wine','pearl','lemon'],['lavender','pearl','violet','peach']],
  [['pine','gold','orange','pearl'],['tan','wine','scarlet','gold'],
   ['scarlet','pearl','midnight','pearl'],['midnight','cyan','violet','cyan']],
  [['violet','cyan','rose','pearl'],['rose','lemon','pearl','peach'],
   ['midnight','scarlet','lemon','orange'],['pearl','violet','cyan','lavender']],
  [['ice','pearl','cobalt','scarlet'],['cobalt','lemon','pearl','lemon'],
   ['scarlet','pearl','gold','midnight'],['mint','teal','pearl','gold']],
  [['midnight','gold','gold','pearl'],['wine','pearl','scarlet','gold'],
   ['pearl','midnight','gold','scarlet'],['pine','lemon','tan','pearl']]
]
// Cel shading ramps go from wheel-arch shadows to specular streaks.
const ramps = {
  mint:     '101f3c 124055 0d5c65 117779 10968e 21b39e 39d1ae 59e6bd 81efc4 a1f9d5 c5ffe7 f2fff7',
  teal:     '101834 0a2544 103959 0f4b6b 12617d 117990 0b919e 11adb0 30c5bc 52e0cb 9ff5de eafff4',
  pine:     '111930 16333a 154340 1c5945 246e4d 338557 45a162 64b774 84ce7e aadd94 dff4bc ffffe3',
  ice:      '15284b 224476 3667a0 4886bd 60a3d9 79bef0 92d3ff a8e4ff c6edff dcf9ff ecfdff ffffff',
  pearl:    '203755 3f5785 5f76a2 7c94bc 95adcb b7c9dd d3e1ec e3ecf5 faf7ed fffce9 fffff6 ffffff',
  cyan:     '121948 233072 144e93 1076b5 109fca 12cce1 1de7ee 44fbfb 75fffd 9fffff c8fefa efffff',
  peach:    '281137 67204b 903356 b4455e ce5864 e87270 fb8d82 ffa396 ffc1a5 ffd7bf ffe6dc fff7ea',
  rose:     '250d38 621543 911859 b71c74 cd2b84 ed3a91 f94faa ff6fb4 ff8ac6 ffaad8 ffd1e7 ffffff',
  lavender: '271545 3d2877 543e91 7059b3 886fc9 a185ed b393fd c3a2ff d7b4ff e9ceff f4e4ff ffffff',
  orange:   '300e27 65152f 95252c b83b15 d85307 eb6613 f4881f ffa32b ffb951 ffcc64 ffe493 fffae0',
  scarlet:  '320f2a 630f34 931131 b6192d d4152b ee2532 ff3c39 ff5b46 ff745d ff997b ffd1ac fff7de',
  wine:     '220d30 390e37 570f3a 70103a 8c1430 9d1b38 be263d d03949 ef4c57 ff7075 ffa591 fff6e3',
  lemon:    '38203a 7a3720 9c490e ba6006 d77c00 f49f05 ffbe0c ffd82a ffee55 fff88c fffcb4 fffff7',
  gold:     '361c28 653320 853e19 a35a14 ba7914 da911d f0af34 fdc04e ffde6f ffea9f fff3ce fffff6',
  tan:      '2c1e30 4d3838 715047 90664f a47e54 bb9864 d5b276 edca88 f9dc99 ffebba fff5d7 fffff6',
  cobalt:   '0c1039 131e59 1a308a 1d44b0 2157d3 2971ee 3389ff 55aaff 74c5ff a0ddff d5faff f6ffff',
  violet:   '180e37 311459 481992 5c1eba 732ad4 8932ea 9a52fc b16aff c18cff d3aaff efd1ff fff6ff',
  midnight: '070c24 0c1430 131c41 152754 1d326b 254487 30569b 416fbd 5991d1 7bb8eb b7d8ff ecfcff'
}
const common = [
  // 0..9 outline, ink, steel and chrome
  '000000 0a1026 141a31 232742 3c4869 606f92 8e9eb9 cddcec f7f3e4 ffffe9',
  // 10..13 rubber
  '0b0d1c 17192c 24273b 353952',
  // 14..21 smoked glass
  '0a142c 152a4c 203f66 2e5681 4776a1 69a1c2 96d5ea e5fcff',
  // 22..27 signal red, 28..31 amber
  '53132f a11229 ea192a ff4540 ff7d59 ffd592 963010 ee6606 ffa718 fff675',
  // 32..39 warm metal, 40..47 lamps
  '68342d 9e4d2c d27836 f2a648 ffd96a fff1cd 3a3243 bb6270',
  '808eab d5e5ea fffff5 fff4c0 851851 1c7d94 27d3e8 bffbff',
  // 48..55 foliage, 56..63 fabric
  '132c33 135244 297150 55aa45 a2cf45 dbff94 833815 4f2d2d',
  '432035 8f343c ef6146 ff895e fbb97e ffe5b1 a91c4e ff4093'
]
function palette (id,look) {
  const pal=new Uint16Array(256)
  function set (offset,s) {
    s.split(' ').forEach((hex,i)=>{
      const rgb=parseInt(hex,16)
      pal[offset+i]=((rgb>>8)&0xf800)|((rgb>>5)&0x7e0)|((rgb>>3)&0x1f)
    })
  }
  set(0,common.join(' '))
  paints[id][look].forEach((h,i)=>set(64+16*i,ramps[h]))
  return pal
}
module.exports={paints,palette}
