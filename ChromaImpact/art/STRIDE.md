# 1.1.2 跑步动作

这是早期版本的制作或验证记录。当前工程与构建要求见[项目首页](../README.md)。`dist/` 中列出的文件是当时的本地产物。

当前版本直接使用 [零](rei.png)、[燎](ryo.png)、[朔夜](saku.png) 的战斗动作图。关节点和部件轮廓记录在 [rig.cjs](../tools/rig.cjs)。动作脚本按关节旋转原图中的身体、手臂、手套、裤腿、鞋与配件，并按远近顺序叠放。

[旧版 1.1.1 参考图](stride-source.png) 由内置 image_gen 生成，保留下列提示词作为版本记录。

> A high-quality character animation reference sheet for an original Japanese 1990s arcade beat-em-up. Landscape 4:3 grid. THREE equal horizontal rows, FOUR equal columns. Exactly 12 full body sprites. Every runner ALL facing right in strict profile. Genuinely transparent background. No letters, no floor, no trails, no shadows. Each row is ONE character, at the SAME size across FOUR different poses in a biomechanically natural sprint cycle. Consistent body proportions, 4.5 heads tall adults. All edges separated by generous transparent space. Black ink outline, saturated hard-edged cel shading, bright accents matching the three references.
> First row: same heroine Rei as first provided sprite sheet, turquoise bob haircut with golden goggles on head, cropped hot pink jacket, long turquoise scarf streaming behind to the left, black trousers with hot pink details, white hi tops. Second row: same Ryo as second sprite sheet, magenta hair, bare muscular arms, golden boxing gloves, sleeveless navy jacket with yellow trim and baggy purple pants, yellow boots. Third row: Saku from third sheet, high long orange ponytail, black windbreaker with bright lime accents, black trousers with straps, white-orange shoes.
> Show four distinct action poses ACROSS EACH ROW from left to right. 1 A runner in the airborne split, near knee lifted forward thigh nearly horizontal, far leg kicking back, NEAR ARM BEHIND with deeply bent elbow, opposite hand up and forward. 2 Weight-bearing passing phase, NEAR foot planted directly under hips, FAR heel folded high behind, elbows bent 90 degrees. 3 OPPOSITE LEG airborne split, NEAR leg extending behind, FAR knee high forward and NEAR arm pumping to the front with fist near chin, far arm back. 4 Opposite passing phase, FAR leg vertical beneath the pelvis running, NEAR heel tucked behind near butt. Fluid, stylish, consistent forward lean. Same physical size, side view. No additional views or marks.

## 编译和检查

- `node tools/run-cycle.cjs` 以地面为基准，解算踝、膝、髋与肩、肘、腕的位置。支撑段先落脚，再把重心移过脚掌，最后从前脚掌蹬离；摆动段收起脚跟、提膝、前伸。两腿错开半个周期，手臂跟随对侧腿。每个周期共 32 张独立姿势，160 像素一个完整周期，每步 80 像素。输出为 [stride.bin](../res/stride.bin)。
- 逻辑每 16 ms 按实际水平位移累积步幅。零、燎和朔夜分别保留原本的速度。脚步声跟随接触点。渲染复用 RGB565 行程编码与左右镜像，落脚时补偿相邻采样之间的像素差。腾空、攻击、受击和闪避依然用原动作。
- 场景图层生成后，原有 480×480 RGB565 临时缓冲改作跑步帧缓存。仅载入当前人物，运行中不读文件，不在板上做关节解算。数据缺失时回退到旧姿势。
- `node tests/gait.cjs` 校验每人的 32 帧独立性、落脚高度、离地、正反向位移和墙边收步。用两版游戏包和同一组输入在 aster-sim 比较 270 帧地面和投影像素，检查跑动时文件读取计数不变。
- `node tools/run-preview.cjs` 录制三人双向跑动，用 1.1.0（`dist/ChromaImpact-1.1.0.ast`） 和 1.1.2（`dist/riscv/osptek-p4/aster.chromaimpact.ast`） 实际输出做原速与半速对比（`dist/RunCompare.mp4`）。
- `node tools/run-preview.cjs --previous` 生成 1.1.1 与 1.1.2 的对比（`dist/RunStyle.mp4`）。
