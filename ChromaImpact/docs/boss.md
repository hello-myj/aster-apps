# 《極彩夜行·重击》首领动画

六个首领各有待机、蓄势、出击、踉跄四张独立全身画。图集用内置 image_gen 生成，以同工程的 [cast.png](../art/cast.png) 作造型参考。原始透明 PNG 及实际提示词见下文。移动、跳跃、受力、碰墙由战斗逻辑决定。画面按角色的脚底锚点和当前动作阶段选帧。

| 首领 | 蓄势与出击 | 战斗细节 | 加载字节 |
|---|---|---|---:|
| 铁臂 | 双钳过顶，向下砸落 | 火星、贴地飞屑和双向冲击波 | 87,054 |
| 灯姬 | 举起双手，俯身施法 | 金色闪光、锁定落点、脉冲光环 | 85,374 |
| 环 | 抬起车头，压低车身猛冲 | 锅炉排烟、轨面火星和高速尾迹 | 103,672 |
| 白潮 | 龙颈竖起，张口扑向地面 | 碎晶、俯冲速度线和落地冲击 | 91,174 |
| 无色 | 大衣张开，弓步推掌 | 坐标光标、高低两道脉冲 | 86,332 |
| 棱镜 | 合翼闭眼，展翼俯冲 | 多彩棱片、锁定光柱和碎镜 | 74,166 |

出招倒数最后 8 个逻辑步显示白色提示和红色轮廓。受击后产生短暂的反向偏移与闪白，破防进入踉跄帧。半血转阶段出现扩散环，倒地时散开碎片。动画读取战斗逻辑时间，暂停、慢动作和命中顿帧都会同步影响特效。

## 重建与验证

在 ChromaImpact 中运行 `node tools/boss.cjs`。脚本按透明通道分离连通区域，把分散的小块和本体分配至同一格，按各自比例与锚点采样成 RGB565 行程。六区共享一个 [boss.bin](../res/boss.bin)，含 32 字节索引共 527,804 字节。

进首领战时仅加载本区，固定缓冲 108 KiB。加载后逐行检查长度和边界，缺失或无效时退回原有首领形象。帧内没有文件读取，也不需要整屏中间缓冲。

运行 `node tools/boss.cjs --check` 可复算文件、逐像素校验两种朝向，并在独立 WASM 中检查损坏资源和 3,240 次绘制的边界。测试使用带行尾哨兵的 494 像素跨度。运行 `node tools/boss.cjs --preview` 会输出预览 PNG 的 Base64 文本。测试依赖同级 aster-sim 的 pngjs 及 aster-sdk 的 WASI clang。可通过 ASTER_WASI_SDK 指定工具链。

## [boss-west.png](../art/boss-west.png)

Create one new professional game animation asset, a landscape 4:3 transparent PNG sprite atlas for Chroma Impact. EXACTLY FOUR COLUMNS × THREE ROWS, TWELVE isolated fully visible sprites. Every same-size square cell padded by empty alpha, no overlap, cropped feet or touching adjacent sprites. One fighter per row in FOUR successive WHOLE BODY animation poses. Everyone is facing to the LEFT, in 3/4 profile, fighting-game side camera, entire silhouettes. Small characters in the lower right of the provided image are design references only. Repose the following three original bosses in vivid 1990s arcade anime style with thick bold black comic ink outlines and flat, high-contrast, glossy cel highlights, hyper-saturated vibrant neon colors, readable at 150px. NO captions, borders, floor, frames, numbers, scene, action trails, cast shadow, stickers, white outline, or extras. Transparent background.
TOP ROW: Same heavy yellow industrial port-crane robot on short powerful legs with enormous striped steel pincers, a crane arm on its back, and red eyes (reference row 3 column 3). Pose 1 ready standing feet apart, fists lowered; pose 2 extends legs lifting both claws HIGH for a double overhead smash; pose 3 bends forward at the waist, slamming BOTH claws down to the floor toward the LEFT; pose 4 reels backwards to right legs splayed, pincers thrown up behind.
MIDDLE ROW: Same glamorous adult neon empress, fiery magenta hair, black and gold long dress, thigh high black boots, radiating gold crown (reference row 3 column 4). Show her entire body. Pose 1 floating poised with open hands cradling magic; pose 2 both hands raised over head summoning energy, face uplifted; pose 3 lunging sharply toward the LEFT with outstretched arm casting a spell, trailing hair and dress behind; pose 4 struck leaning backwards to the right, arms and hair falling loose.
BOTTOM ROW: same furious purple ghost steam locomotive monster with cyan headlamp, dark plum smokestack vapor, cartoon face looking left, a striped magenta front grill, heavy wheels (reference bottom left). Pose 1 rolling, poised; pose 2 reared back like a horse with front wheels off the ground, angry eyes; pose 3 aggressively lunged low to the LEFT with smoke streaming to the right, cyan headlights flaring; pose 4 tilted and buckling from a stunning blow with dazed eyes, wheels akimbo, smoking. Four clearly different silhouettes in each row.

## [boss-east.png](../art/boss-east.png)

Create one new professional game animation asset, a landscape 4:3 transparent PNG sprite atlas for Chroma Impact. EXACTLY FOUR COLUMNS × THREE ROWS, TWELVE isolated fully visible sprites. Every same-size square cell padded by empty alpha, no overlap, cropped feet or touching adjacent sprites. One fighter per row in FOUR successive WHOLE BODY animation poses. Everyone is facing to the LEFT, in 3/4 profile, fighting-game side camera, entire silhouettes. Small characters in the bottom row of the provided image are design references only. Repose the following three original bosses in vivid 1990s arcade anime style with thick bold black comic ink outlines and flat, high-contrast, glossy cel highlights, hyper-saturated vibrant neon colors, readable at 150px. NO captions, borders, floor, frames, numbers, scene, action trails, cast shadow, stickers, white outline, or extras. Transparent background.
TOP ROW: Same emerald green serpentine dragon with ruby eyes, white crystal-spike mane, crystalline scales, coiled tail instead of legs (reference row 4 column 2). Pose 1 coiled in curving S shape poised to strike, proud; pose 2 rearing vertically, mouth opened wide, head pointed skyward, flexed crystal mane; pose 3 lunging diagonally low towards the left, jaws wide, long emerald neck extended like a spring releasing; pose 4 recoiling backwards from impact, jaw and eyes closed, slumped, twisted into a crumpled coil.
MIDDLE ROW: Same imposing faceless corporate director with a completely blank white oval for a head, bright white formal suit and overcoat with black shadows and vivid hot pink lining, black shirt, red tie, white gloves and shoes (reference row 4 column 3). Pose 1 standing calmly with arms crossed facing left; pose 2 powerfully spreading his arms wide and raising hands above head, coat open; pose 3 lunging dramatically towards the LEFT with outstretched palm strike, billowing coat streaming behind him; pose 4 stumbling backwards, doubled over in pain, arms dangling.
BOTTOM ROW: same alien four-point floating symmetrical dimensional mirror crystal, dark diamond prism core, single red eye, huge rainbow-colored angular faceted crystalline wings at sides (reference row 4 column 4). Pose 1 symmetrical with eye open, wings out; pose 2 crystal wings raised vertically to gather energy, eye closed; pose 3 tilting sharply towards LEFT, huge red eye glaring wide, wings folded back like a diving falcon; pose 4 dark centre eye dimmed and blinking, crystal wings breaking apart drooping down, fractured. Four clearly different silhouettes in each row.
