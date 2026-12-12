#pragma once

/* Zero-based district, scene and page. Scenes 0–4 use this district's favor.
 * Scene 5 uses the total number of allied districts, from zero to six. */
const char *chapter_title(int d);
int scene_pages(int scene);
const char *line_who(int d, int scene, int page, int path, int favor);
const char *line_text(int d, int scene, int page, int path, int favor);
