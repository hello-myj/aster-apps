// Covered galleries have two portals joined by four projected edges. Raster
// the ceiling by row and the walls by column. The opening onto the next bend
// is the unobstructed view from the normal road camera.
static void tunnel(int segment) {
    Section sec = r.arc[segment];
    float near_z = high(-4, sec.begin - r.z), far_z = sec.end - r.z;
    if (far_z <= near_z || near_z >= FAR) return;
    Scan a = projection(near_z), b = projection(low(FAR, far_z));
    int top = a.y - a.w * 155 / 100, roof = b.y - b.w * 155 / 100;
    bool neon = r.region == 3;
    Ink base0 = neon ? 0x190e : 0x218b, base1 = neon ? 0x52bf : 0xff19;
    if (roof > top) {
        for (int y = max(0, top); y < min(480, roof); y++) {
            int q = (y - top) * 256 / (roof - top);
            int x = a.x + (b.x - a.x) * q / 256;
            int w = a.w + (b.w - a.w) * q / 256;
            int span_w = w * 117 / 100;
            int pos = 20736 / max(w, 1) + (int)(r.z * 10);
            Ink tint = (pos % 55 < 5) ? INK : (pos % 55 < 9) ? 0x420e : base0;
            span(x - span_w - 2, y, 2 * span_w + 5, tint);
            FOR (side, 2) {
                int t = side ? 1 : -1;
                int u = x + t * w * 54 / 100;
                span(u - w / 11, y, 2 * w / 11, BLACK);
                if (pos % 110 < 81) {
                    span(u - w / 14, y, w / 7 + 1, base1);
                    span(u - w / 23, y, w / 11 + 1, WHITE);
                }
                span(x + t * w * 96 / 100, y, max(1, w / 29), t > 0 ? base1 : neon ? PINK : 0xe606);
            }
        }
    }
    for (int side = -1; side <= 1; side += 2) {
        int p = a.x + side * a.w * 116 / 100, s = b.x + side * b.w * 116 / 100;
        int n = mag(p - s), dir = sign(s - p);
        if (!n) continue;
        for (int j = 0; j <= n; j++) {
            int col = p + dir * j;
            if ((unsigned)col >= 480) continue;
            int y = top + (roof - top) * j / n;
            int lower = a.y + (b.y - a.y) * j / n;
            int w = a.w + (b.w - a.w) * j / n;
            int pos = 20736 / max(w, 1) + (int)(r.z * 10);
            int h = lower - y;
            Ink tint = (pos % 80 < 4) ? BLACK : (pos % 80 < 12) ? base0 : neon ? 0x292f : 0x4acf;
            box(col, y, 1, h + 1, tint);
            box(col, y + h * 7 / 10, 1, h * 3 / 10, base0);
            box(col, y + h * 14 / 17, 1, h / 13, INK);
            box(col, y + h * 14 / 17, 1, max(1, h / 37), pos % 29 < 16 ? LEMON : CORAL);
            box(col, y + h / 5, 1, max(1, h / 14), neon ? (side < 0 ? PINK : MINT) : 0xd5f4);
            if (pos % 170 < 52) {
                box(col, y + h / 3, 1, h / 5, INK);
                if (pos % 170 > 4 && pos % 170 < 47)
                    box(col, y + h * 36 / 100, 1, h / 7, side < 0 ? CORAL : base1);
            }
        }
    }
    if (near_z > 0) {
        int h = max(2, a.w / 5), w = a.w * 116 / 100;
        box(a.x - w - h, top - h, 2 * (w + h), h, INK);
        box(a.x - w - h, top - h, 2 * (w + h), h / 3, colors[r.region].rail);
        FOR (k, 2) {
            int col = a.x + (k ? w : -w - h);
            box(col, top, h, a.y - top, NAVY);
            box(col + h / 3, top, max(1, h / 3), a.y - top, base1);
            box(col + h / 4, top + h / 3, h / 2, h / 2, MINT);
        }
        FOR (k, 3) {
            int x = a.x + (k - 1) * w * 2 / 3;
            box(x - h / 2, top - h, h, h, BLACK);
            line(x - h / 3, top - h * 2 / 3, x, top - h / 4, max(1, h / 6), MINT);
            line(x + h / 3, top - h * 2 / 3, x, top - h / 4, max(1, h / 6), MINT);
        }
    }
}
