#include "road.h"

const char *const names[8] = {"夏满", "贺浪", "阿橘", "严松", "苏闪", "叶冬", "乔岚", "二响"};
const char *const region_names[6] = {"青岬港", "橘子坂", "杉雾谷", "霓虹湾", "雪线台", "天风岭"};
const char *const bylines[6] = {"海风与船笛", "夕阳装满一筐", "听水车说话",
                                "凌晨点歌台", "一只红手套",   "给八岁的我"};
const char *const car_names[7] = {"薄荷七号", "浪尖", "满筐", "森旅", "频闪", "白隼", "北辰"};
const char *const tricks[7] = {"飞信", "破浪", "丰收", "铁壁", "相移", "白翼", "追日"};
const char *const gifts[7] = {
    "吸来整条路上的信件与邮币，带护盾冲刺。", "爆发力最强。持续冲刺，还能撞开路障。",
    "吸附持续更久。每收一封信延长喷射。",     "护盾持续六秒。撞到障碍会触发反冲加速。",
    "穿过车流和障碍。每次穿越都会补充能量。", "腾空越过障碍，落地时获得第二次推进。",
    "沿赛道自动过弯。出弯时再加速一次。"};
// Peak cruise, acceleration, steering response. The numbers are deliberately
// close: the signature manoeuvre and the feel in corners matter more.
const int motor_specs[CARS][3] = {{163, 81, 88}, {171, 76, 80}, {161, 92, 84}, {159, 76, 94},
                                  {169, 85, 78}, {166, 86, 91}, {170, 80, 90}};
const char *const tracks[SONGS] = {
    "夏天挂上五挡", "扳手与冰汽水", "海风八公里", "橘色后视镜",  "杉间回声",   "雨刷摇摆", "雪线以北",
    "第一缕金",     "浪尖超车",     "蜜糖急转",   "穿林破雾",    "霓虹逆流",   "冰上火花", "追上朝阳",
    "信纸的温度",   "下一公里",     "夜半兜风",   "寄往明天",    "汽笛冰淇淋", "风车小调", "水车泡茶",
    "靠窗第二桌",   "热可可慢车",   "星图一毛钱", "把夏天寄出去"};
const char *const goals[] = {"限时送达", "收取来信", "漂移喷射", "易碎急件", "穿投递门", "车手对决",
                             "腾空落地", "穿过车流", "跟车借风", "完好投递", "冲刺接力"};
const char *const lesson[] = {"自动加油，左右转向。弯道按住漂移，火花亮起后松开加速。",
                              "对准白色信封。漂移喷射会扩大收取范围。",
                              "入弯按住漂移，出现蓝色火花就能松手喷射，金色更快。",
                              "远离路障和车尾。红白护栏也会损伤货物。",
                              "从两面蓝旗下方通过，门柱之间的发光路面就是目标。",
                              "先冲线就能赢得赛车。落后时跟在车尾，可以借风追上。",
                              "对准橙色跳台，落地就有喷射。途中能越过路障。",
                              "避开碰撞再超车，擦肩而过会额外回能。",
                              "跟在车尾的蓝色风线上借风。按住刹车可跟车。",
                              "护住整个邮包。躲闪来不及时，可以用车技挡掉撞击。",
                              "穿过蓝门补充时间。每一棒结束都能挑一次补给。"};

// Letters denote road type, digits the length in 24 m units.
// l/r are sweepers, L/R hairpins. b is a bridge, t a covered gallery,
// c a section open on the sea side, f a split median with two lanes.
// A vertical bar marks the checkpoint before the next sector.
// The order of bends, straightaways and landmarks is authored per delivery.
const Order orders[ORDERS + REMIX] = {
    {"鱼画的地址", "6c5r4.5l5b4r4.4l5c|4.5l3b5r4.4L5c4r4.5c|4.4r5b5l4.4L4r6.4R6c", CORNERS, 3, 7, 0},
    {"散落的蓝边信", "5.6l4c4r6.5b4l4.5r5c|4c4L4l5.4r5b4R4c5l4r4.|4b5r4.5l3L4c5R4.5r4l6c", LETTERS, 14, 10,
     1},
    {"海风练习曲", "5c5r3.5L5b4l3.6r4.4R5c|4.5r4L4b3r4.5l4f5R4l4.4r4c|5c4R4l4b5L4r3.4R5c4l4.5L4r6.",
     CORNERS, 11, 12, 1},
    {"玻璃浮球", "6.4l5b4r3.5c4L5.4r4f6.4l5c|4.4l4R5b3L4c4r5.4l5b4R4.4l6c|4.5l4f4R4r3.4L4b4r5c5L4r4.5R6c",
     CARE, 4, 14, 1},
    {"船笛响三声",
     "5.4r4b4l3c4R6.4l5b6r4.4L6c|4c4r5b4L4.4r5L5c4r4f4l4R4.4l4b|4c4L4r3.5l4R4f4l4b5R4L5c4r5.4l6c", FLAGS,
     12, 15, 2},
    {"浪尖上的红灯",
     "6c5l3.5r6b4L4c5R3.4l4b4r4.5R6c|4b5r4L4.5R4l4b4r5f4L5c4r5.4R4l4b|4.4l4R4b5l4f5R5c4L4r3.4R4l5b4L4r6c|4.4R4l4c4L4r4b4R3.4L4r5c4l5R6.",
     VS, 0, 14, 2},

    {"第一筐早橘", "6.5l4.4r6c4R5.5l5b4r6.|4.4l4r5b4R4l3.4r4f4L5c4r5.4L4.|5b4r5L4.4l4R5c4r5b4L4r4.5R4l5.",
     LETTERS, 17, 14, 2},
    {"风车的影子",
     "5b4r5.5l4f4r5.5L5.4l4r6b|4b4l4R4.4r5L5c4r4f4l4.4R5b4r4.|4.4l5c4R4l4.5r5b4L4r5.4R4l4b4R6.", AIR, 12,
     14, 1},
    {"三轮车队", "5.4r6.4l5c4r7.4L5.4r4b6.|5.4l4r5.4L5b4r4c5R4.4l4R6.5l4b|4.4R4l5.4l4f4R4.5r4L5t4r5.5l4R5.",
     PASS, 17, 24, 2},
    {"竹筐里的晴天",
     "6.4l4c4L4r5.6t4r3.5l5b4R6.|4.4r4L5b5R4l4.4L4r5c4R4l4.4r4b|5.4l5t4R4r5b4L5r4.4L4f5r4l4R6c", CARE, 4,
     16, 2},
    {"果园折返跑",
     "5c4R4.5l4L5b4r4l5.4R4f5r5.4L5.|5c4l4R4.4R4l4b3L4r4L4t4R4l5.4R4l5.|4b4L4r5f4L4r4.4R4l4L4b4r4l4R4L5r6.",
     CORNERS, 14, 17, 3},
    {"橘红发卡弯",
     "6.4R5c5l4f4r5.4L5t4l3.5r4R5b5L6.|4.4L4r4c4R4l4b4L4r5f4R4L4.5r4l6c|4b4r4L3.5r4R5t4l4R4.5L5b4r4L5.|4c4L4l5b4R4r4L4f5r5.4L5r4.4R4l6.",
     VS, 0, 17, 2},

    {"雾里的水声", "6b4r5.5l5t4R4.4r4L6b4l6.|4b5r4.5L4t4l5R4b5r4L5.4r4L5b|4.5l4r4b5L4t4r5.4l4L5b4R4r4.4L5.",
     FLAGS, 14, 16, 2},
    {"旧木桥", "6.5l5b4r6.5L4b4r6.4R5t5l6.|5.4R4b5l4L5t4r5b4L4r5.4R4l6.|4b5l4.4L4r4f5R4l5b4r4L4.4R5l4b4r6.",
     AIR, 13, 16, 2},
    {"谷底回旋",
     "5.4R4l4.5L4t5r4l5b4L3.4r4R5.|4.4L4r4R4l4b4L4r5t4R4l4L4r4.4L4r5b|4.4R4l4L4b4r4L4.4l4R4t4l4R4.4r4L5.",
     CORNERS, 16, 17, 3},
    {"写给护林员",
     "5b4l6.4R5c4l4t4L5.6r4b5R5.4l5.|4.4r4L5.4l4R4b4l4L5t5R4r5b4L4r5.|4.4l5f4R4r4L5.4R4l4t4R4l4b5L5r6.",
     LETTERS, 20, 18, 2},
    {"不能停的秒针",
     "6.5r4b4L4t4R4.5l4f5r4.4L4b5r6.|5b4r4L4.4R4l4b4r4R4f4L5r4t4L5.4r4b|4.4l4R4l4b4L4r4L5.4r4R4l4t4L4r4L6b",
     CLOCK, 0, 21, 3},
    {"绿灯穿林",
     "6.5L4b4r5.4l4R6t5l4.4R5b4L4r6.4l4R6.|4t4R5l4b4r4L4r4.5l4R4t4L4r4.4L6b|4.4r4R4l4b4L4r4t4l4R4r5f5L4r5.|4b4l4R4t4L4r4L4.4l4R5t4r4L4b4R5l4r6.",
     VS, 0, 19, 3},

    {"十点的点歌单",
     "5.4r5b5l4f6.5R4t4l4.4r4L6b|4.5r4L5b4l4R5t4R4l4.4r5f5l4R5b|5.4L4r5.4R4l4b5R4t4l4L5b4r4L5.4r5.", PASS,
     19, 26, 2},
    {"隧道里的回拨",
     "6.4R5t4l4t5r5b4L4.5r4t4L5.4r6.|4b4l4R6t4r4L4b5r5.4L4l4t4r5b|4.4R4l5b4L4.5r6t4R4l4b4L4r5.4l4R6b",
     TRAIL, 14, 24, 2},
    {"零时换台",
     "6b5l4r6.4R5b4l4t4L4.5r4f5L6.|4t4L4r4.4l4R5b4r4f4L4l4R5t4l4r6.|5b4r4L4t4l4R4.5r4L4l5t4r4.4R4l4R4b",
     FLAGS, 16, 19, 3},
    {"过期的磁带",
     "5.4l5t5R4r5.4L6b4l4f5r5.4R4t4L6.|4.4R4l4t4r4L5.4R5b4l4r4L5t4r4L4.|4b4l4R4r4f4L4r5b4R4l4.5L4r5t4L4r5.",
     CARE, 4, 18, 3},
    {"雨刷打拍子",
     "5t4L4r4b4R4.4l5t5r4L4f4R4l6.4L5b|4t4r4L4l4R4b4r4L4.4R3l4R4b4L4r4L4t4r5.|4.4R4l4L4r5b4L4r4R4.4L4l4R4t4R4l5b4L6.",
     CORNERS, 18, 20, 3},
    {"电波追逐战",
     "6b4l5R4t4r4.4L6f4r5b4R4.4l4t4L5r5.4R6b|4t4l4R5.4r4L5b4R4l4.4L4r4t4R4l5b|4.4r4L5b4R4l5f4R4l4t4L4r4L4.4R4l4b|5.4L4r4t4l4R4b4L4r4R4.4l4R4t4r4L5b4r6.",
     VS, 0, 21, 3},

    {"山下还是夏天",
     "6.5r5b5l5.4L5t4r4R5.6l4b5R6.|4.4l4R4t4r4L4b4l4R5.4L4r4t4L4l4R5.|4.4R4l5b4L4r4.4r4L5t4R4l5b4L4r4.4L6.",
     LETTERS, 22, 19, 3},
    {"缆车的约定",
     "6b4l5.4R6t4l5.4r4L6.5r4b4L5.|4t4L5b4r4R5.4l4L4b4r4l4R5t4R4l5.|4b5R4l4f4r4L5.4R4l4t4r4L4b4R4l5.5r5.",
     AIR, 15, 18, 3},
    {"除雪车的尾灯",
     "6.4L5b5r5.4l6t5R5.4l5b4r6.5L6.|4.5r4l5b4R5t4l4R5.5l4r4b4L4r4L5.|4.4l4R5t4l4.4r4L4R5b4r5.4L4r5t4R5.",
     TRAIL, 16, 24, 3},
    {"保温瓶",
     "6t4L5b5r4.5R4l5t4L5.4r5b4R4.4l6.|4b4l4R4.5L4r4b4R4l4t4L5r4.4l4R4r5b|4t4r4L4b4R5l4.4L4r4f4R4l4b4L4r4L5.",
     CARE, 4, 19, 3},
    {"雪道以外",
     "6.4r4l4.4R4b4l5t5R4.5L4r4f4L5.4R6b|4b4r4L5.4l4R4t4R4l4.4r4L4b4l4R4L4r5.|4.4L4r5t4l4R4f4r4l4L5b4R4l4.5r4L4r6b",
     FLAGS, 17, 20, 4},
    {"雪落在后窗",
     "6.5R4l4b4L5t4r5.4l4R5b4L5.4r4t4R5l4.4L6.|4.4r4L4t4R5l4b4l4R4.4L4r4L4b4R4l5.|4b5L4r4.4R4l4L5t4r4L4r4f4R5l4b|4.5r4L4t4R4l4L4.4r4L4l4b4R4r4L4r5t4R6.",
     VS, 0, 22, 4},

    {"云上的信箱",
     "6c4l5b4r5.4L5t4r4R5c4l5b4R4.5L6c|5.4r4L4c4R4l4b5L4r5c4R4l4.4L4r4L4b4r5.|4c4l4R4r4t4l4R4b4L4r4c4R4l4L4r5.4R6c",
     LETTERS, 25, 21, 3},
    {"星图折痕",
     "6.4R4l4b4L4r6c4l5R4.4r4L5t4R4l4.5R6.|4c4R4l4L4b4r4L4r4.4L4l4R4c4L4r4R4l4b4R5.|4.4l4R4r4L4t4R4l4R4f4L4r4L4.4r4L4R4l6c",
     CORNERS, 21, 23, 4},
    {"极光试投",
     "6c4r4L5b4r5.4L4f4r4.5R5b4l5t4R6.4l6c|4b4l4R4c5r4L4.4l4R4l5b4r4L4t4L5r4.4R6c|4.4R4l4t5r4L4b4l4R5c4L4r4.4R4l4f4r4L5.",
     AIR, 17, 22, 3},
    {"最后一班邮车",
     "6.4l5b4R4.5r5t4L4.4l4R5c4l4f4r5b4L6.|4.5r4L4r4b4l4R4c4R4l4.4L4r4t4R5l4f4r5.|5c4L4r4R4.5l4R4b4r4L4l4c5R4r4t4L4r5b4l5.",
     PASS, 22, 30, 4},
    {"山顶等你",
     "6b4r4.4l4R4t4l4b4R4L4.5r4f4L5c4r4.4L6c|4.4R4l5c4L4r4f4L4r4R4t4l4R5b4L4r4.4R4l5c|4.4r4L4b4R4l4L4c4r4L4.4l4R4t4R4l4b4L4r6.",
     CLOCK, 0, 25, 5},
    {"两声喇叭",
     "7c4L5b4r4.4R4t4l5c4L4r4.4R5b4l4f4R5.4r4L4.4R6c|5c4r4L4t4R4l4b4L4r4c4l4R4.4L4r4L4b4R4l4.|4t4L4r4.4r4L4c4R4l4b4R4l4L4r4f4R4l5.4r5c|4b4R4l4R4.4L4r4t4R4l4L4c4r4L4r4b4R4l4R4l7c",
     VS, 0, 27, 5},

    // Optional postmark trials with independent ratings.
    {"浮标之间", "5c4r5.5l5b4R5c4l4.4r5c|4b5R4l4c4L4r4.4l4R5b4L4r5c|4c4l5R3.4L5b4r4L5c4r5.4R6c", FLAGS, 13,
     16, 3},
    {"白帆车阵", "6.5r6b4L6.4r5.4l6c4R6.|5.4L4r4b4R4l5.4l4R5c4r4L4b|5.4R5l4b4L4r5c4R4l5.4r5b", PASS, 16, 23,
     3},
    {"灯塔零碰撞", "5.4L5b4R5.4l4f4r4c4L6.|4c4r4L5b4R4l4.4L5r4b4l5c|4b5l4R4.4r4f4L4r5c4l4R5.", PATROL, 0,
     10, 3},
    {"筐底的橘子", "6.4r5b4L6.4r5.4l5b4R6.|4.4L4r4c4R4l4.4L5b4r4L4r6.|4b4R5l4f4r4L4.4l4R4c4L4r5.", LETTERS,
     20, 16, 3},
    {"逆风高跳", "6b4R5.4l5.4L5t4r4.4R6b|4c4l4R5b4r4L4.4L4r5b4R4l4.|4.4r4L4b4R5l5t4l4R4r4.4L5.", AIR, 13,
     17, 3},
    {"金色连弯", "5.4l4R4.4L4r5b4l4R4.4L4r5.|4.4L4r4R4l4b4R4l4L4r4.4R4l5.|4b4R4l4L4r4.4L4r4L4t4R4l4R5.",
     CORNERS, 16, 18, 4},
    {"追着松针", "6.4L5b4r6t4L5.4r5b4L6.|4.4R4l5b4r4L4t4R4l4.4L4r4b|4b4l4R5t4L4r4.4R4l5b4r4L5.", TRAIL, 14,
     24, 3},
    {"溪谷邮门", "6b4L5.5r4l5b4R5t4L5.4r6.|4t4l4R5.4L5r4b4R4l4.5r4L5b|4.4r4L4l4b4R4l4R5t4L4r4.4R6b", FLAGS,
     15, 19, 4},
    {"木轮竞速", "6.4r4L4b4R4t4l4R4.5L4r4L6.|4b4L4r4L4t4R4l4.4L5r4b4R4l4.|4t4R5l4.4r4L4r4R4b4L4r4L4l5.",
     CLOCK, 0, 21, 5},
    {"四分半钟前", "6b4L5t5r4.5L4f5r4.5R5b4L5.|4.4L5r4t4R4l4b4L4r4R5.4l4R5.|4b4r4L4l4t4R4r4f4L4l4R4b4r5.",
     LETTERS, 21, 20, 4},
    {"穿针引线", "6.4R5b4l5.4R5t4l5b4R5.4l5.|4b4L4r4.4R4l4R4t4r4L5.4r4L5.|4.4r4L5b4R4l5t4l4R4.4L4r6b", PASS,
     18, 26, 4},
    {"末班电台",
     "6.4l4R4.4L4r4b4L4r4.5R4l4t4L6.|4.4l4R4L4r4t4L4r4R4.4l4R4L4r4b|4b4R4l4L4r4L4.4R4l4L4r4t4R4l5.",
     CORNERS, 19, 20, 5},
    {"白桦小径", "6.4L5b4r4.5L4t5r4f4L6.|4t4R4l5.4L4r4t4L4l4R4b5r4L4.|4.4r4L4b4R4l4.4L4r5t4R4l5.", PATROL,
     0, 11, 4},
    {"风雪借道", "6t4r5.5L4b4R6.4r5b4L5.4r6.|4.4L4r4b4R4l4t4r4L4.4l4R5b|4b4r4L4t4l4R4.5r4L4b4R4l5.", TRAIL,
     19, 24, 4},
    {"无翼滑翔", "6.4r5b4L6.4r5t4L5.5R5b4l6.|4b4r4L4.4l4R4t4L4r4b4L4r4R5.|4.4R4l4t4L4r4b4r4L4R4.4l4R5.",
     AIR, 16, 19, 4},
    {"北斗七星",
     "5b4l4R4.4L4r5c4L4.4r5R4t4L5.4r6c|4.4r4L4l4b4R4l4R4t4L4r4c4R4l4.|4c4L4r5b4R4l4.4r4L4l4f4R4r5.", FLAGS,
     18, 22, 5},
    {"八分钟的光",
     "5c4R5b4l4t4r4L5.4R4l5b4L4r4.4R6c|4b4L4r4R4.4L4r4c4R4l4t4L4r4L4.|4.4R4l4R4b4l4L4r4c4L4r4R4l4L6c",
     CLOCK, 0, 23, 6},
    {"写给第一名",
     "6c4r4L5.4R4t4l5b4L4r5.4R4l4f4R5.4l4R6c|4c4R4l4R4r4b4L4r4t4R4l4L4r4b5.|4.4l4R4l4L4r4c4R4l4R5t4L4r4L5.|4b4r4L4l4t4R4l4L4r4.4R4l4R4c4L4r6c",
     VS, 0, 27, 6}};

int zone_of(int id) {
    return id < ORDERS ? id / 6 : (id - ORDERS) / 3;
}
int local_id(int id) {
    return id < ORDERS ? id % 6 : (id - ORDERS) % 3;
}
int length_of(int id) {
    const char *p = orders[id].route;
    int n = 0;
    while (*p) {
        if (*p == '|') {
            ++p;
            continue;
        }
        n += 24 * (*p - '0');
        p += 2;
    }
    return n;
}
int race_gold(int id) {
    // Gold is for a fast, clean run; checkpoints don't add to this target.
    int target = 54 + orders[id].rating + (id >= ORDERS ? 1 : 0);
    return length_of(id) * 100 / target + (id == 0 ? 290 : 130);
}
int pace_limit(int id, int pace) {
    int rating = orders[id].rating;
    int target = 41 + rating * 2 + (id >= ORDERS ? 2 : 0);
    if (orders[id].task == CLOCK) target += 2;
    if (orders[id].task == TRAIL) target -= 4;
    if (id == 0) target = 36;
    if (pace == EASY) target -= 10;
    if (pace == HARD) target += 3;
    return length_of(id) * 100 / target + (id == 0 ? 520 : pace == EASY ? 660 : 320);
}
int race_limit(int id) {
    return pace_limit(id, save.slows);
}
void goal_text(char *s, int n, int id) {
    const Order *q = orders + id;
    switch (q->task) {
        case CLOCK:
            aster_snprintf(s, n, "%d 秒内送达", race_limit(id) / 100);
            break;
        case LETTERS:
            aster_snprintf(s, n, "收取 %d 封信", q->goal);
            break;
        case CORNERS:
            aster_snprintf(s, n, "漂移喷射 %d 次", q->goal);
            break;
        case CARE:
            aster_snprintf(s, n, "碰撞不超过 %d 次", q->goal);
            break;
        case FLAGS:
            aster_snprintf(s, n, "穿过 %d 道蓝门", q->goal);
            break;
        case VS:
            aster_snprintf(s, n, "抢在%s前冲线", names[zone_of(id) + 1]);
            break;
        case AIR:
            aster_snprintf(s, n, "飞跃 %d 座跳台", q->goal);
            break;
        case PASS:
            aster_snprintf(s, n, "超越 %d 辆车", q->goal);
            break;
        case TRAIL:
            aster_snprintf(s, n, "累计借风 %d 秒", q->goal);
            break;
        case PATROL:
            aster_snprintf(s, n, "全程零碰撞");
            break;
        default:
            aster_snprintf(s, n, "送信接力");
            break;
    }
}

int extra_goal(int id) {
    const Order *q = orders + id;
    switch (q->task) {
        case LETTERS:
        case FLAGS:
        case AIR:
            return q->goal + 2;
        case CORNERS:
        case TRAIL:
        case PASS:
            return q->goal + 1;
        case CARE:
        case VS:
            return 0;
        case PATROL:
            return 3 + zone_of(id) / 2;
        default:
            return 2 + zone_of(id);
    }
}
void star_text(char *s, int n, int id) {
    Task task = orders[id].task;
    int goal = extra_goal(id);
    if (!goal)
        aster_snprintf(s, n, "全程零碰撞");
    else if (task == CLOCK || task == CORNERS || task == PATROL)
        aster_snprintf(s, n, "漂移喷射 %d 次", goal);
    else if (task == TRAIL)
        aster_snprintf(s, n, "累计借风 %d 秒", goal);
    else if (task == PASS)
        aster_snprintf(s, n, "干净超车 %d 辆", goal);
    else if (task == FLAGS)
        aster_snprintf(s, n, "穿过 %d 道蓝门", goal);
    else if (task == AIR)
        aster_snprintf(s, n, "飞跃 %d 座跳台", goal);
    else
        aster_snprintf(s, n, "收取 %d 封信", goal);
}
