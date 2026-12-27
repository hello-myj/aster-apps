#include "road.h"

View v;
static const int lengths[SONGS] = {56471, 60000, 62951, 58435, 53333, 60952, 61091, 65085, 60759,
                                   59178, 54684, 55814, 59178, 63614, 61538, 56104, 65455, 66977,
                                   39184, 41739, 43636, 36923, 44651, 42667, 209600};
int duration(int id) {
    return (unsigned)id < SONGS ? lengths[id] : 0;
}
int next_order(void) {
    return min(ORDERS - 1, save.cleared);
}
void save_clock(char *s, int n, int cs) {
    cs = max(0, cs);
    aster_snprintf(s, n, "%02d:%02d.%d", cs / 6000, (cs / 100) % 60, (cs % 100) / 10);
}
void message(const char *s) {
    v.toast = 1800;
    format(v.note, "%s", s);
    v.dirty = true;
}
static bool vocal(void) {
    return !(save.flags & NO_VOCALS);
}
static int road_score(void) {
    if (v.mode == MARATHON) return 15;
    if (v.mode == MAIN && v.theme_ride && vocal()) return THEME;
    return r.task == VS ? 8 + v.region : 2 + v.region;
}
static void soundtrack(void) {
    switch (v.scene) {
        case TITLE:
            music(vocal() ? THEME : 0);
            break;
        case TOWN:
        case LOCAL:
            music(local_theme());
            break;
        case LETTER:
            if (v.theme_ride && vocal() && !v.reading && v.act != HAND)
                music(THEME);
            else
                music(v.act == BOSS ? 8 + v.region : v.act == HAND ? 17 : 14);
            break;
        case ENDING:
            music(vocal() ? THEME : 17);
            break;
        case RELAY:
        case BREAK:
        case RUN_END:
            music(15);
            break;
        case DRIVE:
            music(road_score());
            break;
        case PLAYLIST:
        case TUNES:
            music(v.radio_paused ? -1 : v.radio);
            break;
        case GALLERY:
            music(v.gallery_from == PLAYLIST ? (v.radio_paused ? -1 : v.radio) : 1);
            break;
        case HUB:
            music(music_track() == THEME && vocal() ? THEME : 1);
            break;
        case PAUSED:
        case RESULT:
        case FINISH:
        case SETTINGS:
        case GUIDE:
            break;
        default:
            music(1);
            break;
    }
}
void on_track_end(int id) {
    if (v.scene == PLAYLIST || v.scene == TUNES || (v.scene == GALLERY && v.gallery_from == PLAYLIST)) {
        v.radio = (v.radio + 1) % SONGS;
        v.dirty = true;
        soundtrack();
    } else if (id == THEME && v.mode == MAIN &&
               (v.scene == DRIVE || (v.scene == PAUSED && v.from == DRIVE) || v.scene == LETTER ||
                ((v.scene == SETTINGS || v.scene == GUIDE) && v.drawer == PAUSED && v.from == DRIVE))) {
        v.theme_ride = false;
        music(v.scene == LETTER ? 14 : road_score());
    } else
        music(id);
}
void show(Scene scene) {
    if (live_drive() || v.scene == FILM) engine(0, 0);
    // Keep the physics clock independent from the display. Only fast action
    // requests 60 Hz; menus and map stay at the original display budget.
    if (aster_app_set_framerate(scene == DRIVE || scene == FILM ? 60 : FRAME_HZ) != ASTER_OK)
        aster_app_set_framerate(FRAME_HZ);
    v.scene = scene;
    v.age = 0;
    v.accum = 0;
    v.toast = 0;
    v.count = 0;
    v.primary = v.focus = -1;
    v.dirty = true;
    v.hidden = false;
    clear_input();
    if (scene == GARAGE) {
        v.rotation = 64 * 40;
        v.spin = 700;
        car_load(v.car, 0);
    }
    if (scene == ROUTES || scene == RELAY || scene == PRACTICE || scene == PLAYLIST) world_load(v.region);
    soundtrack();
}
void pause_game(void) {
    if (!live_drive()) return;
    v.from = v.scene;
    show(PAUSED);
}
void hub(void) {
    v.order = next_order();
    v.mode = MAIN;
    v.region = zone_of(v.order);
    show(HUB);
}
static void choose_page(int district, int mode) {
    v.region = (district + DISTRICTS) % DISTRICTS;
    v.mode = mode;
    if (mode == EXTRA) {
        v.order = ORDERS + v.region * 3;
        while (v.order % 3 < 2 && save.stars[v.order]) v.order++;
    } else
        v.order = clamp(save.cleared, v.region * 6, v.region * 6 + 5);
    world_load(v.region);
    v.focus = -1;
}
static void board(int mode) {
    choose_page(v.region, mode);
    show(ROUTES);
}
static void garage(void) {
    v.garage_from = v.scene;
    v.garage_mode = v.mode;
    v.garage_order = v.order;
    v.garage_region = v.region;
    v.car = save.car;
    v.paint = save.paint[v.car];
    show(GARAGE);
}
static void leave_trial(void) {
    v.mode = v.garage_mode;
    v.order = v.garage_order;
    v.region = v.garage_region;
    show(GARAGE);
}
static void start_leg(void) {
    v.mode = MARATHON;
    int d = v.relay % 6;
    v.region = d;
    v.order = d * 6 + (save.trips + v.relay / 6 * 2 + d * 3) % 5;
    start_race();
}
void start_race(void) {
    int car = v.mode == CRUISE ? v.car : v.mode == MARATHON ? v.relay_car : save.car;
    race_init(v.order, car);
    show(DRIVE);
}
void start_order(int id, Mode mode) {
    if ((unsigned)id >= COUNT(orders)) return;
    if ((id < ORDERS && id > save.cleared) || (id >= ORDERS && save.cleared <= zone_of(id) * 6)) {
        message(id >= ORDERS ? "先完成本区第一单" : "先送完前一单");
        cue(FX_ERR);
        return;
    }
    v.theme_ride = mode == MAIN && vocal() && (v.scene == TITLE || v.scene == HUB);
    v.order = id;
    v.region = zone_of(id);
    v.mode = mode;
    if (mode == MAIN) {
        if (!save.stars[id]) {
            begin_story(id % 6 == 5 ? BOSS : STATION);
            return;
        }
    }
    start_race();
}
static void cash(int n) {
    save.credit = clamp(save.credit + n, 0, 999999);
}
static void statistics(void) {
    save.meters = min(99999999, save.meters + (int)r.z);
    save.drifts = min(9999999, save.drifts + r.bends);
    save.letters = min(9999999, save.letters + r.post);
    save.passes = min(9999999, save.passes + r.passes);
    save.combo = max(save.combo, r.best_combo);
    save.style_best = max(save.style_best, r.points);
    save.top = max(save.top, r.fastest);
    if (r.won) {
        save.wins++;
        if (!r.hurt) save.flawless++;
    }
}
// Commit at the finish line. Closing the app during the victory animation
// never loses a stamp or grants the one-time reward twice.
void finish_line(void) {
    v.reward = v.record = v.cleared = v.unlock = v.secret = v.medal = 0;
    v.stars = r.stars;
    if (v.mode != CRUISE) {
        statistics();
        if (v.mode == MARATHON) {
            v.relay_score += (int)r.z;
            v.relay_bonus = max(0, race_time());
            v.reward = (r.won ? 12 : 0) + r.cash;
            v.relay_total += v.reward;
            if (v.relay_score > save.record) {
                save.record = v.relay_score;
                v.record = 1;
            }
        } else if (r.won) {
            int id = r.id;
            v.cleared = !save.stars[id];
            v.record = save.best[id] == 0 || save.best[id] > r.centis;
            if (v.record) save.best[id] = r.centis;
            v.medal = max(0, r.stars - save.stars[id]);
            save.stars[id] = max(save.stars[id], r.stars);
            if (v.mode == MAIN && save.cleared == id) {
                save.cleared++;
                save.last = next_order();
                if (!(save.cleared % 6)) v.unlock = unlocked();
                if (id == 0) save.flags |= TUTORIAL_DONE;
            }
            if (id == 35) {
                save.endings |= 1;
                if (seals() == 6) {
                    save.endings |= 2;
                    v.secret = 1;
                }
            }
            v.reward = r.cash + r.post + min(12, r.points / 800) + v.medal * 6 + (v.cleared ? 20 : 4) +
                       (v.unlock ? 35 : 0);
        } else
            v.reward = r.cash / 2;
        cash(v.reward);
        store();
        clip_finish();
    }
    show(FINISH);
    cue(r.won ? FX_WIN : FX_LOSE);
}
void finish_race(void) {
    if (v.mode == MARATHON) {
        show(r.won ? BREAK : RUN_END);
        return;
    }
    show(RESULT);
}
static void progress(void) {
    if (v.mode == CRUISE) {
        leave_trial();
        return;
    }
    if (!r.won) {
        start_race();
        return;
    }
    if (v.mode == EXTRA) {
        if (local_id(v.order) < 2)
            start_order(v.order + 1, EXTRA);
        else
            board(EXTRA);
    } else if (local_id(v.order) == 5)
        begin_story(HAND);
    else if (v.order + 1 <= save.cleared)
        start_order(v.order + 1, MAIN);
    else
        board(MAIN);
}
static void leave_drive(void) {
    if (v.from == TOWN) {
        show(PRACTICE);
        return;
    }
    if (v.mode == MARATHON)
        show(RELAY);
    else if (v.mode == CRUISE)
        leave_trial();
    else
        show(ROUTES);
}
static void back(void) {
    switch (v.scene) {
        case TITLE:
            break;
        case HUB:
            show(TITLE);
            break;
        case SETTINGS:
        case GUIDE:
            show(v.drawer);
            break;
        case GALLERY:
            show(v.gallery_from);
            break;
        case TUNES:
            show(PLAYLIST);
            break;
        case RECORDS:
            show(v.record_from);
            break;
        case DETAILS:
            show(ROUTES);
            break;
        case FILM:
            film_event(0);
            break;
        case LETTER:
            if (v.reading)
                show(GALLERY);
            else
                board(v.mode);
            break;
        case ENDING:
            if (v.reading)
                show(ALBUM);
            else
                hub();
            break;
        case PLAYLIST:
            if (v.radio_from == TITLE)
                show(TITLE);
            else
                hub();
            break;
        case PRACTICE:
        case ROUTES:
        case ALBUM:
        case RELAY:
            hub();
            break;
        case PAUSED:
            show(v.from);
            break;
        case DRIVE:
        case TOWN:
            pause_game();
            break;
        case LOCAL:
            town_event(1);
            break;
        case RESULT:
            if (v.mode == CRUISE)
                progress();
            else
                show(ROUTES);
            break;
        case TUNING:
            show(GARAGE);
            break;
        case GARAGE:
            show(v.garage_from);
            break;
        case BREAK:
        case RUN_END:
            show(RELAY);
            break;
        default:
            hub();
            break;
    }
}
static void carousel(int step) {
    if (v.scene == GARAGE) {
        v.car = (v.car + step + CARS) % CARS;
        v.paint = save.paint[v.car];
        v.rotation = 64 * 40;
        v.spin = 520;
        car_load(v.car, 0);
    } else if (v.scene == PLAYLIST) {
        v.radio = (v.radio + step + SONGS) % SONGS;
        if (v.radio >= 2 && v.radio < 14) {
            v.region = (v.radio - 2) % 6;
            world_load(v.region);
        }
        v.radio_paused = false;
        soundtrack();
    } else if (v.scene == GALLERY) {
        do {
            v.photo = (v.photo + step + 24) % 24;
        } while (!print_open(v.photo));
        v.hidden = false;
    } else if (v.scene == GUIDE)
        v.page = (v.page + step + 8) % 8;
    else if (v.scene == TUNES) {
        v.page = (v.page + step + 3) % 3;
        v.focus = -1;
    } else if (v.scene == PRACTICE) {
        v.region = (v.region + step + 6) % 6;
        world_load(v.region);
    } else if (v.scene == ROUTES)
        choose_page(v.region + step, v.mode);
}
static void choose_car(void) {
    if (v.car > unlocked()) {
        message("赢下本地对决后可开走");
        cue(FX_ERR);
        return;
    }
    int cost = paint_price(v.paint);
    if (!(save.owned[v.car] & bit(v.paint))) {
        if (save.credit < cost) {
            message("邮币不足，再送几封信吧");
            cue(FX_ERR);
            return;
        }
        cash(-cost);
        save.owned[v.car] |= bit(v.paint);
    }
    save.car = v.car;
    save.paint[v.car] = v.paint;
    store();
    cue(FX_UNLOCK);
    show(v.garage_from);
    message("赛车已就位");
}
static void upgrade(int id) {
    int price = gear_price(id);
    if (save.gear[id] >= 3 || save.credit < price) {
        cue(FX_ERR);
        message(save.gear[id] >= 3 ? "已经满级" : "邮币不够");
        return;
    }
    cash(-price);
    save.gear[id]++;
    store();
    cue(FX_UNLOCK);
    message("已升级，全车队生效");
}
static void set(int value) {
    if (value == 0)
        save.slows = (save.slows + 1) % 3;
    else
        save.flags ^= value;
    if (value == RADIO_OFF || value == NO_VOCALS) {
        if (save.flags & RADIO_OFF)
            music(-1);
        else if (v.drawer == PAUSED)
            music(v.from == TOWN ? local_theme() : road_score());
        else
            music(vocal() ? THEME : 1);
    }
    store();
}
int supply(int slot) {
    // Tickets always remain available. Rotate the permanent upgrades and
    // replace those which have reached their cap with a parcel of coins.
    if (!slot) return 0;
    int n = 0;
    FOR (i, 5) {
        int k = 1 + (i + v.relay * 2) % 5;
        if (v.relay_pick[k] >= (k == 2 ? 2 : 3)) continue;
        if (++n == slot) return k;
    }
    return 6;
}
static void new_relay(void) {
    v.relay = v.relay_score = v.relay_total = 0;
    v.relay_bonus = 1780;
    v.relay_car = save.car;
    FOR (i, COUNT(v.relay_pick)) v.relay_pick[i] = 0;
    save.trips = (save.trips + 1) % 100000;
    store();
    start_leg();
}
void action(Action a, int value) {
    v.dirty = true;
    if (a != NONE && a != PLAY_TRACK) cue(a == RETURN ? FX_BACK : FX_TAP);
    switch (a) {
        case BEGIN:
            start_order(next_order(), MAIN);
            break;
        case HOME:
            hub();
            break;
        case RETURN:
            back();
            break;
        case SETUP:
        case LEARN:
            v.drawer = v.scene;
            v.page = 0;
            show(a == SETUP ? SETTINGS : GUIDE);
            break;
        case BOARD:
            board(MAIN);
            break;
        case CHALLENGE:
            board(EXTRA);
            break;
        case PICK:
            v.order = value;
            break;
        case CHANGE:
            carousel(value);
            break;
        case PLAY:
            start_order(v.order, v.mode);
            break;
        case SHOP:
            garage();
            break;
        case COAT:
            v.paint = value;
            break;
        case BUY:
            choose_car();
            break;
        case TUNE:
            show(TUNING);
            break;
        case UPGRADE:
            upgrade(value);
            break;
        case ACCESSORY:
            if (save.quests[value] >= 3) {
                save.equipped = save.equipped == value + 1 ? 0 : value + 1;
                store();
            } else
                message("完成对应小镇的三次投递");
            break;
        case TRIAL:
            v.mode = CRUISE;
            v.order = max(0, v.car - 1) * 6;
            v.region = zone_of(v.order);
            start_race();
            break;
        case ADVANCE:
            if (v.scene == LETTER || v.scene == ENDING)
                story_next(false);
            else if (v.scene == LOCAL)
                town_event(0);
            else
                progress();
            break;
        case SKIP:
            story_next(true);
            break;
        case AGAIN:
            if (v.mode == MARATHON)
                new_relay();
            else
                start_race();
            break;
        case QUIT:
            leave_drive();
            break;
        case RESUME:
            show(v.from);
            break;
        case VOLUME:
            set(value);
            break;
        case RECORD:
            v.record_from = v.scene;
            show(RECORDS);
            break;
        case INFO:
            show(DETAILS);
            break;
        case PREVIEW:
            film_event(value);
            break;
        case OPEN_ALBUM:
            show(ALBUM);
            break;
        case PHOTO:
            if (!print_open(value)) {
                message("完成本区第一单后收录");
                break;
            }
            v.gallery_from = v.scene;
            v.photo = value;
            show(GALLERY);
            break;
        case VIEW:
            v.hidden = !v.hidden;
            break;
        case ART:
            read_story();
            break;
        case CREDIT:
            if (!(save.endings & bit(value))) {
                message(value ? "通关并收齐六枚小镇邮戳" : "通关后收录");
                break;
            }
            play_ending(value, true);
            break;
        case THEME_PLAYER:
            v.radio = THEME;
            v.radio_from = TITLE;
            v.radio_paused = false;
            show(PLAYLIST);
            break;
        case RADIO:
            v.radio_from = HUB;
            v.radio_paused = false;
            show(PLAYLIST);
            break;
        case MUSIC:
            v.page = v.radio == THEME ? 0 : v.radio / 8;
            show(TUNES);
            break;
        case TRACK:
            v.radio = value;
            v.radio_paused = false;
            if (value >= 18 && value < THEME)
                v.region = value - 18;
            else if (value >= 2 && value < 14)
                v.region = (value - 2) % 6;
            show(PLAYLIST);
            break;
        case SLOT:
            save.cassette = save.cassette == v.radio + 1 ? 0 : v.radio + 1;
            store();
            message(save.cassette ? "小镇兜风已指定本曲" : "已恢复各镇主题曲");
            break;
        case PLAY_TRACK:
            v.radio_paused = !v.radio_paused;
            soundtrack();
            break;
        case STREET:
            v.region = zone_of(next_order());
            show(PRACTICE);
            break;
        case INTERACT:
            town_event(value + 2);
            break;
        case RETAKE:
            rush_begin();
            break;
        case ROUND:
        case DELIVERY:
            if (v.region <= unlocked()) {
                if (a == ROUND)
                    rush_begin();
                else
                    visit_town();
            } else
                message("沿主线抵达这里后开放");
            break;
        case GO_RELAY:
            show(RELAY);
            break;
        case START_RELAY:
            new_relay();
            break;
        case PICKUP:
            if (value < 6)
                v.relay_pick[value]++;
            else {
                cash(30);
                v.relay_total += 30;
                store();
            }
            v.relay_bonus = min(3600, v.relay_bonus + 400 + (value == 0 ? 700 : 0));
            v.relay++;
            start_leg();
            break;
        default:
            break;
    }
}
void tick(int dt) {
    v.time = (v.time + dt) % 3600000;
    v.age = min(3600000, v.age + dt);
    if (in_minigame()) local_update();
    if (v.toast) {
        v.toast = max(0, v.toast - dt);
        v.dirty = true;
    }
    if (v.scene == FILM) {
        clip_step(dt);
        v.dirty = true;
    } else if (live_drive()) {
        bool first_bend = v.scene == DRIVE && r.teacher && !r.bends && r.t - r.teacher < 62;
        int hz = v.scene == TOWN        ? (save.slows == EASY     ? 40
                                           : save.slows == NORMAL ? 52
                                                                  : 60)
                 : first_bend           ? 40
                 : r.difficulty == EASY ? 48
                                        : 60;
        v.accum += dt * hz;
        while (v.accum >= 1000 && live_drive()) {
            v.accum -= 1000;
            if (v.scene == TOWN)
                town_step();
            else
                race_tick();
            v.pressed = 0;
        }
        v.dirty = true;
    } else if (v.scene == FINISH && v.age >= 980)
        finish_race();
    else if (v.scene == GARAGE) {
        v.spin = max(0, v.spin - dt);
        if (!v.spin && !(save.flags & REDUCE)) v.rotation = (v.rotation + dt) % 4096;
        v.dirty = true;
    } else if (v.scene == PLAYLIST || v.scene == ENDING || v.scene == LETTER || v.scene == RESULT ||
               v.scene == TITLE || v.scene == HUB || v.scene == LOCAL || v.scene == PRACTICE)
        v.dirty = true;
}
void draw(void) {
    v.count = 0;
    v.primary = -1;
    if (v.scene == DRIVE || v.scene == FINISH || v.scene == FILM)
        race_render();
    else if (v.scene == DETAILS)
        route_card();
    else if (v.scene == TOWN || v.scene == LOCAL)
        town_draw();
    else if (v.scene == LETTER || v.scene == ENDING)
        story_render();
    else
        ui_render();
    if (v.focus >= v.count) v.focus = -1;
    if (v.primary < 0 && v.count) v.primary = 0;
    if (v.focus >= 0 && v.keyboard) {
        Button b = v.buttons[v.focus];
        FOR (i, 4) {
            int k = i % 2 ? 1 : -1, h = i / 2 ? 1 : -1;
            int x = b.x + (k > 0 ? b.w - 3 : 1), y = b.y + (h > 0 ? b.h - 3 : 1);
            line(x, y, x - 10 * k, y, 3, WHITE);
            line(x, y, x, y - 10 * h, 3, WHITE);
        }
    }
    if (v.toast || v.failed || art_error) render_note();
}
