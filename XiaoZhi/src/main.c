/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "codec.h"
#include "view.h"

static const char greeting[] =
    "{\"type\":\"hello\",\"version\":1,\"transport\":\"websocket\","
    "\"audio_params\":{\"format\":\"opus\",\"sample_rate\":16000,"
    "\"channels\":1,\"frame_duration\":60}}";

static Screen ui;
static uint32_t progress, repaint, ws, capture, channels, rate, pcm, key_down;
static int dirty, paused, abort_sent, release_pending;
static char session[SESSION], url[ASTER_WS_URL_LIMIT + 1];
static Profile profile;
static aster_ws_message_t rx;
static int16_t input[2048];
static unsigned tx_bytes, play_pos, play_samples, sent, received;
static Phase pressed_at;

static void change(Phase phase)
{
    static const char *labels[] = {
        "setup", "offline", "connect", "hello", "ready", "arm", "record",
        "send", "wait", "play", "drain", "abort"
    };
    ui.phase = phase;
    ui.entered = progress = ui.now;
    ui.pressed = 0;
    dirty = 1;
    aster_logf(ASTER_LOG_INFO, "XZ state=%s rc=%d", labels[phase], ui.error);
}

static void close_audio(void)
{
    if (capture) (void)aster_audio_capture_close(capture);
    if (pcm) (void)aster_pcm_close(pcm);
    capture = pcm = tx_bytes = play_pos = play_samples = 0;
    codec_clear();
    forget(input, sizeof(input));
}

static void close_link(void)
{
    if (ws && aster_ws_close(ws) == ASTER_EAGAIN) {
        release_pending = 1;
        return;
    }
    ws = release_pending = 0;
}

static const char *explain(int rc)
{
    switch (rc) {
    case ASTER_EPERM: return "检查应用权限和服务授权";
    case ASTER_ECERT: case ASTER_ETLS: return "检查服务证书和信任设置";
    case ASTER_ECLOCK: return "先同步设备时间";
    case ASTER_EBUSY: return "音频或网络正被其他应用占用";
    case ASTER_ENETUNREACH: case ASTER_EDNS: return "检查无线网络和主机地址";
    case ASTER_ENODEV: case ASTER_ENOTSUP: return "设备缺少所需的音频或网络服务";
    case ASTER_ETIMEDOUT: return "等待超时，请检查网络";
    case ASTER_EPROTO: return "检查服务授权和协议版本";
    case ASTER_ENOSPC: return "录音缓冲已满，请检查网络";
    case ASTER_EIO: return "音频处理失败";
    default: return "连接中断，请检查网络和授权";
    }
}

static void disconnect(int error)
{
    close_audio();
    close_link();
    forget(&profile, sizeof(profile));
    forget(&rx, sizeof(rx));
    forget(session, sizeof(session));
    forget(ui.heard, sizeof(ui.heard));
    forget(ui.reply, sizeof(ui.reply));
    ui.error = error;
    ui.notice = error ? explain(error) : "仅在点按后连接";
    change(url[0] ? IDLE : SETUP);
}

/* Only the endpoint is retained between attempts. Never open a connection
 * to a replacement profile until the user has seen its new host. */
static void load_profile(int connect)
{
    int rc = profile_read(&profile);
    unsigned n = 0;
    if (!rc) {
        const char *host = profile.url + 6;
        while (host[n] && host[n] != '/') ++n;
        if (!n || n >= sizeof(ui.host) || aster_gfx_text_w(14, host, n) > 820)
            rc = ASTER_EINVAL;
    }
    ui.error = 0;
    if (rc || ui.check) {
        url[0] = ui.host[0] = 0;
        ui.error = ui.check ? ui.check : rc == ASTER_ENOENT ? 0 : rc;
        ui.notice = ui.check ? "检查固件服务和编解码器" :
                    rc == ASTER_ENOENT ? "自检通过，请添加服务配置" : "无法读取有效的服务配置";
        change(SETUP);
    } else if (connect && !strcmp(profile.url, url)) {
        ui.notice = "";
        change(CONNECTING);
        return;
    } else {
        memcpy(url, profile.url, strlen(profile.url) + 1);
        memcpy(ui.host, profile.url + 6, n);
        ui.host[n] = 0;
        ui.notice = connect ? "服务地址变更，请核对后再连接" : "自检通过，请确认服务地址";
        change(IDLE);
    }
    forget(&profile, sizeof(profile));
}

static void check(void)
{
    aster_svc_info_t svc;
    int rc = aster_svc_query(ASTER_SVC_PCM, ASTER_SVC_MAJOR, 0, &svc);
    if (!rc && ((svc.op_mask & 0x3e) != 0x3e || svc.max_io_bytes < 4096)) rc = ASTER_ENOTSUP;
    int protocol = protocol_check(), codec = codec_check();
    ui.check = rc ? rc : protocol ? protocol : codec;
    aster_logf(ASTER_LOG_INFO, "XZ offline %s protocol=%d opus=%d pcm_query=%d net=0 mic=0",
               ui.check ? "FAIL" : "PASS", protocol, codec, rc);
    load_profile(0);
}

static int command(const char *body)
{
    char json[256];
    int n = session[0] ?
        aster_snprintf(json, sizeof(json), "{\"session_id\":\"%s\",%s}", session, body) :
        aster_snprintf(json, sizeof(json), "{%s}", body);
    return aster_ws_send(ws, ASTER_WS_OPCODE_TEXT, json, n);
}

static int arm(void)
{
    int rc = command("\"type\":\"listen\",\"state\":\"start\",\"mode\":\"manual\"");
    if (rc) return rc;
    aster_audio_info_t info = {.size = sizeof(info), .version = 1};
    rc = aster_audio_capture_open(&info, sizeof(info));
    if (rc <= 0) return rc == ASTER_EAGAIN ? ASTER_EBUSY : rc ? rc : ASTER_EIO;
    capture = (uint32_t)rc;
    if (info.bits != 16) return ASTER_ENOTSUP;
    channels = info.channels;
    rc = capture_setup(info.sample_rate, channels);
    if (rc) return rc;
    sent = received = 0;
    change(RECORDING);
    return 0;
}

static void finish_recording(void)
{
    int rc = aster_audio_capture_finish(capture);
    if (rc) disconnect(rc);
    else change(SENDING);
}

/* Do not touch the encoder again while the WS slot owns the next packet.
 * A final partial capture is padded exactly once, then listen.stop follows. */
static int upload(void)
{
    for (int budget = 0; budget < 6; ++budget) {
        if (tx_bytes) {
            int rc = aster_ws_send(ws, ASTER_WS_OPCODE_BINARY, packet, tx_bytes);
            if (rc) return rc;
            ++sent;
            tx_bytes = 0;
            progress = ui.now;
            return 0;
        }
        if (!capture) {
            int rc = command("\"type\":\"listen\",\"state\":\"stop\"");
            if (!rc) change(WAITING);
            return rc;
        }
        unsigned bytes = capture_limit() * 2 * channels;
        if (bytes > sizeof(input)) bytes = sizeof(input);
        int n = aster_audio_capture_read(capture, (uint8_t *)input, bytes);
        if (n < 0) return n;
        if (n == 0) {
            if (ui.phase != SENDING) return ASTER_EIO;
            int rc = aster_audio_capture_close(capture);
            if (rc) return rc;
            capture = 0;
        } else if ((unsigned)n > bytes || n % (2 * channels) ||
                   capture_feed(input, n / (2 * channels))) return ASTER_EIO;
        int encoded = capture_encode(!capture);
        if (encoded < 0) return encoded;
        tx_bytes = (unsigned)encoded;
    }
    return 0;
}

/* Never consume the next WS message until this complete Opus packet has
 * reached the PCM queue. In particular tts.stop must not overtake a short
 * write or a prefill shorter than the configured threshold. */
static int play(void)
{
    unsigned bytes = (play_samples - play_pos) * 2;
    if (bytes > 4096) bytes = 4096;
    int n = aster_pcm_write(pcm, decoded + play_pos, bytes);
    if (n < 0) return n;
    if (!n || (n & 1) || (unsigned)n > bytes) return ASTER_EIO;
    play_pos += (unsigned)n / 2;
    progress = ui.now;
    return 0;
}

static int response(const Message *m)
{
    if (!strcmp(m->type, "error") || !strcmp(m->type, "alert")) return ASTER_EPERM;
    if (ui.phase == HELLO) {
        if (strcmp(m->type, "hello")) return ASTER_EPROTO;
        memcpy(session, m->session, sizeof(session));
        rate = m->rate;
        change(READY);
        return 0;
    }
    if (m->session[0] && session[0] && strcmp(m->session, session)) return ASTER_EPROTO;
    if (!strcmp(m->type, "stt") && ui.phase >= RECORDING) {
        memcpy(ui.heard, m->text, sizeof(ui.heard));
        dirty = 1;
    }
    if (strcmp(m->type, "tts")) return 0; /* no remote controls or tool calls */
    if (!strcmp(m->state, "start")) {
        if (ui.phase != WAITING || capture || pcm) return ASTER_EPROTO;
        int rc = speaker_setup(rate);
        if (rc) return rc;
        aster_pcm_config_t cfg = {rate, 1, 4096, rate * 60 / 1000};
        rc = aster_pcm_open(&cfg, &pcm);
        if (rc) return rc == ASTER_EAGAIN ? ASTER_EBUSY : rc;
        change(PLAYING);
    } else if (!strcmp(m->state, "sentence_start") && ui.phase == PLAYING) {
        memcpy(ui.reply, m->text, sizeof(ui.reply));
        dirty = 1;
    } else if (!strcmp(m->state, "stop")) {
        if (ui.phase != PLAYING || !pcm) return ASTER_EPROTO;
        change(DRAINING);
    }
    return 0;
}

static int receive(void)
{
    int rc = aster_ws_recv(ws, &rx, sizeof(rx));
    if (rc) return rc;
    if (rx.opcode == ASTER_WS_OPCODE_TEXT) {
        Message m;
        rc = parse_message(rx.data, rx.length, &m);
        return rc ? rc : response(&m);
    }
    if (rx.opcode != ASTER_WS_OPCODE_BINARY) return ASTER_EPROTO;
    if (ui.phase == RECORDING || ui.phase == SENDING) return 0;
    if (ui.phase != PLAYING || !pcm) return ASTER_EPROTO;
    int n = speaker_decode(rx.data, rx.length);
    if (n < 0) return n;
    play_pos = 0;
    play_samples = (unsigned)n;
    ++received;
    return play();
}

static int drain(void)
{
    aster_pcm_status_t st;
    int rc = aster_pcm_status(pcm, &st);
    if (rc) return rc;
    if (st.state == ASTER_PCM_ERROR) return st.last_error ? st.last_error : ASTER_EIO;
    if (st.state == ASTER_PCM_DRAINED) {
        aster_logf(ASTER_LOG_INFO, "XZ turn tx=%u rx=%u underruns=%u", sent, received, st.underruns);
        close_audio();
        change(READY);
        return 0;
    }
    return st.state == ASTER_PCM_DRAINING ? 0 : aster_pcm_finish(pcm);
}

static int step(void)
{
    if (ui.phase == RECORDING && ui.now - ui.entered >= 30000)
        finish_recording();
    if (ui.phase <= IDLE) return 0;
    if (ui.phase == ABORTING && ui.now - ui.entered >= 1000) {
        disconnect(0);
        return 0;
    }
    uint32_t limit = ui.phase == READY ? 90000 : ui.phase == WAITING ? 30000 :
                     ui.phase == CONNECTING ? 16000 : ui.phase == HELLO || ui.phase == PLAYING ? 10000 : 5000;
    if (ui.now - progress >= limit) return ASTER_ETIMEDOUT;
    if (ui.phase == DRAINING) return drain();
    if (!ws) {
        int rc = aster_ws_connect_with_headers(url, strlen(url), profile.headers,
                                                strlen(profile.headers), 15000);
        if (rc <= 0) return rc ? rc : ASTER_EIO;
        ws = (unsigned)rc;
        forget(&profile, sizeof(profile));
        return 0;
    }
    if (play_pos < play_samples) return play();
    aster_ws_status_t status;
    int rc = aster_ws_status(ws, &status, sizeof(status));
    if (rc) return rc;
    if (status.state >= ASTER_WS_STATE_CLOSING && !status.queued)
        return status.error ? status.error : ASTER_EPIPE;
    if (status.state < ASTER_WS_STATE_READY) return 0;
    switch (ui.phase) {
    case CONNECTING:
        rc = aster_ws_send(ws, ASTER_WS_OPCODE_TEXT, greeting, sizeof(greeting) - 1);
        if (!rc) change(HELLO);
        return rc;
    case ARMING:
        return arm();
    case RECORDING: case SENDING:
        if (status.queued) {
            rc = receive();
            if (rc && rc != ASTER_EAGAIN) return rc;
        }
        return upload();
    case ABORTING:
        if (!abort_sent) {
            rc = command("\"type\":\"abort\"");
            if (!rc) abort_sent = 1;
            return rc;
        }
        if (!status.pending) disconnect(0);
        return 0;
    default:
        return receive();
    }
}

static void activate(int button)
{
    if (!button || (release_pending && button == 1)) return;
    if (button == 2) {
        if (ui.phase == READY) disconnect(0);
        else {
            disconnect(0);
            paused = 1;
            aster_app_exit(0);
        }
        return;
    }
    switch (ui.phase) {
    case SETUP: check(); break;
    case IDLE: load_profile(1); break;
    case READY:
        ui.heard[0] = ui.reply[0] = 0;
        change(ARMING);
        break;
    case RECORDING: finish_recording(); break;
    case SENDING: case WAITING: case PLAYING: case DRAINING:
        close_audio();
        abort_sent = 0;
        change(ABORTING);
        break;
    default: disconnect(0); break;
    }
}

int aster_app_init(void)
{
    int rc = view_init();
    if (rc) return rc;
    ui.now = aster_time_now_ms();
    check();
    (void)aster_app_set_framerate(45);
    return 0;
}

void aster_app_event(const aster_event_t *e)
{
    if (paused) return;
    ui.now = aster_time_now_ms();
    if (release_pending) close_link();
    if (e->type == ASTER_EVENT_TOUCH && !e->u.touch.slot) {
        int hit = view_hit(e->u.touch.x, e->u.touch.y);
        if (e->u.touch.action == ASTER_TOUCH_DOWN) {
            pressed_at = ui.phase;
            ui.pressed = hit;
        } else if (e->u.touch.action == ASTER_TOUCH_UP) {
            int confirmed = pressed_at == ui.phase && ui.pressed == hit;
            ui.pressed = 0;
            dirty = 1;
            if (confirmed) activate(hit);
            return;
        } else if (hit != ui.pressed) ui.pressed = 0;
        dirty = 1;
        return;
    }
    if (e->type == ASTER_EVENT_KEY) {
        unsigned code = e->u.key.code;
        if (!e->u.key.pressed) {
            if (code == key_down) key_down = 0;
        } else if (!key_down && (code == 28 || code == 57 || code == 1)) {
            key_down = code;
            activate(code == 1 ? 2 : 1);
        }
        return;
    }
    if (e->type != ASTER_EVENT_FRAME) return;
    int rc = step();
    if (rc && rc != ASTER_EAGAIN) disconnect(rc);
    int animate = ui.phase == RECORDING || ui.phase == PLAYING;
    if (dirty || ui.now - repaint >= (animate ? 200u : 2000u)) {
        rc = view_draw(&ui);
        if (rc < 0 && rc != ASTER_EAGAIN) {
            disconnect(rc);
            paused = 1;
            aster_app_exit(rc);
            return;
        }
        dirty = rc < 0;
        repaint = ui.now;
    }
}

void aster_app_pause(void)
{
    paused = 1;
    key_down = 0;
    disconnect(0);
}

void aster_app_resume(void)
{
    paused = 0;
    ui.now = aster_time_now_ms();
    load_profile(0);
}

void aster_app_stop(void) { aster_app_pause(); }
void aster_app_destroy(void) { aster_app_pause(); view_close(); }
