// SPDX-License-Identifier: GPL-3.0-or-later
// Run the packaged WASM and real libopus against deterministic ABI 5 services.
// No network sockets, audio devices, system identifiers, or profile files.
const assert = require("node:assert/strict");
const path = require("node:path");
const fs = require("node:fs");

const pkg = fs.readFileSync(process.argv[2] ||
    path.resolve(__dirname, "../../build/xiaozhi/dist/riscv/aster.xiaozhi.ast"));
function section(offset) {
    const p = pkg.readUInt32LE(offset);
    return pkg.subarray(p, p + pkg.readUInt32LE(offset + 4));
}
const manifest = JSON.parse(section(12));
assert.equal(manifest.id, "aster.xiaozhi");
assert.deepEqual(manifest.permissions, ["fs", "net", "pcm", "mic"]);
assert.equal(manifest.abi.target, "5.0.0");
assert.ok(section(28).length);
const moduleWasm = new WebAssembly.Module(section(20));
const profile = [
    "url=wss://voice.invalid/v1", "token=TEST_ONLY", "device_id=local-fixture",
    "client_id=client-fixture", ""
].join("\r\n");
const hello = {
    type: "hello", transport: "websocket", session_id: "test-session",
    audio_params: {format: "opus", sample_rate: 24000, channels: 1, frame_duration: 60}
};
const EAGAIN = -15;

function machine(config = profile, options = {}) {
    let time = 0xffffff00, ptr = 0, status = 0, finished = false, drained = false;
    let socket = false, mic = false, pcm = false, writes = 0, net = 0, media = 0;
    let left = 0, offset = 0, retry, staged, release = true;
    const rate = options.rate || 48000, channels = options.channels || 2;
    const samples = Math.ceil(rate * 0.137);
    const logs = [], sent = [], queue = [], accepted = [], frames = [];
    const text = (p, n) => memory.toString("utf8", p, p + n);
    const string = p => text(p, memory.indexOf(0, p) - p);
    const unpack = (p, n) => Array.from(new Uint32Array(memory.buffer, p, n));
    const put = (p, ...words) => new Uint32Array(memory.buffer, p, words.length).set(words);
    const span = (p, n) => Buffer.from(memory.subarray(p, p + n));

    function call(route, a, b, c, d, e) {
        const sid = route >>> 16, op = route & 255;
        assert.equal((route >> 8) & 255, 1);
        if (sid === 1) {
            if (op === 1) {
                assert.deepEqual(unpack(b, 3), [2, 1, 0]);
                put(d, 1, 0, 62, 4096);
                return options.query || 0;
            }
            if (op === 2) return time;
            if (op === 3) { logs.push(text(b, c)); return 0; }
            if (op === 4) { assert.equal(memory.readInt32LE(b), 0); return 0; }
        }
        if (sid === 3 && op === 5) return 0;
        if (sid === 9) {
            if (op === 7) { put(c, 22); return 0; }
            if (op === 8) return 0;
            if (op === 9) { put(b, 32, 1, 0, 480, 480, 960, 0x1002, 1); return 0; }
            if (op === 2) return Math.ceil([...text(b, c)].reduce((w, ch) => w + a * (ch.charCodeAt(0) < 128 ? 0.55 : 1), 0));
            if (op === 1) {
                const [, start, count, arena, size] = unpack(b, 9);
                assert.ok(count <= 96 && size <= 2048);
                const labels = [];
                for (let i = 0; i < count; i++) {
                    const [cmd, xy, font, off, len] = unpack(start + i * 24, 6);
                    if (cmd !== 7) continue;
                    assert.ok(off + len <= size);
                    const label = text(arena + off, len);
                    assert.ok((xy & 65535) < 480 && (xy >>> 16) < 480);
                    assert.ok((font & 65535) <= 48 && !label.includes("\ufffd"));
                    labels.push(label);
                }
                frames.push(labels.join(" "));
                return count;
            }
        }
        if (sid === 8) {
            if (op === 1) {
                assert.equal(text(a,b), "/data/xiaozhi.conf");
                assert.equal(c, 1);
                if (config === null) return -6;
                ptr = 0;
                put(d, 15);
                return 0;
            }
            if (op === 2) {
                const msg = Buffer.from(config);
                const n = Math.min(c, 11, msg.length - ptr);
                msg.copy(memory, b, ptr, ptr + n);
                ptr += n;
                return n;
            }
            if (op === 5) return 0;
        }
        if (sid === 11) {
            net++;
            if (op === 2) {
                const args = unpack(a, 12);
                assert.deepEqual(args.slice(0, 6), [48, 1, 5, 1, 15000, 0]);
                assert.equal(text(args[6], args[7]), "wss://voice.invalid/v1");
                assert.equal(text(args[10], args[11]), "Authorization: Bearer TEST_ONLY\r\n" +
                    "Protocol-Version: 1\r\nDevice-Id: local-fixture\r\nClient-Id: client-fixture\r\n");
                if (options.network) return options.network;
                socket = true;
                return 31;
            }
            assert.ok(socket && a === 31);
            if (op === 3) {
                put(b, 56, 1, 5, 2, options.failed ? 7 : 4, options.failed || 0, 0, 0,
                    Number(queue.length > 0), 0, 0, 0, 0, 0);
                return 0;
            }
            if (op === 4) {
                const [, , flags, , , , data, capacity] = unpack(c, 8);
                if (b === 1) {
                    const bytes = span(data, capacity);
                    if (retry) {
                        assert.deepEqual(bytes, retry);
                        retry = null;
                    } else if (options.retry) {
                        retry = bytes;
                        return EAGAIN;
                    }
                    if ((flags >>> 8) === 1) sent.push(JSON.parse(bytes));
                    else {
                        assert.equal(flags >>> 8, 2);
                        assert.ok(bytes.length > 1 && bytes.length <= 512);
                        sent.push(bytes);
                    }
                    return 0;
                }
                assert.equal(b, 2);
                if (!queue.length) return EAGAIN;
                const item = queue.shift(), binary = Buffer.isBuffer(item);
                const bytes = binary ? item : Buffer.from(typeof item === "string" ? item : JSON.stringify(item));
                assert.ok(bytes.length <= capacity);
                bytes.copy(memory, data);
                put(c + 8, (binary ? 2 : 1) << 8);
                put(c + 32, bytes.length);
                return 0;
            }
            if (op === 6) {
                if (options.retry && release) { release = false; return EAGAIN; }
                socket = false;
                return 0;
            }
        }
        if (sid === 5) {
            media++;
            assert.ok(!pcm);
            if (op === 16) {
                assert.ok(!mic);
                if (options.mic) return options.mic;
                mic = true;
                finished = false;
                left = samples;
                offset = 0;
                put(a, 24, 1, rate, channels, 16, 0);
                return 41;
            }
            assert.ok(mic && a === 41);
            if (op === 17) {
                if (!left) return finished ? 0 : EAGAIN;
                const n = Math.min(left, c / channels / 2, 555);
                assert.ok(Number.isInteger(n) && n > 0);
                for (let i = 0; i < n * channels; ++i)
                    memory.writeInt16LE(((offset + i) % 256 - 128) * 120, b + i * 2);
                left -= n;
                offset += n * channels;
                return n * channels * 2;
            }
            if (op === 18) { finished = true; return 0; }
            if (op === 19) { mic = false; return 0; }
        }
        if (sid === 2) {
            media++;
            assert.ok(!mic);
            if (op === 1) {
                assert.ok(!pcm);
                const hz = options.output || 24000;
                assert.deepEqual(unpack(b, 4), [hz, 1, 4096, hz * 0.06]);
                if (options.pcm) return options.pcm;
                status = 1;
                pcm = true;
                put(d, 51);
                return 0;
            }
            assert.ok(pcm && a === 51);
            if (op === 2) {
                assert.ok(c > 0 && c <= 4096 && !(c % 2) && status < 3);
                const data = span(b, c);
                if (staged) assert.deepEqual(data.subarray(0, staged.length), staged);
                if (options.stall || ++writes % 3 === 1) { staged = data; return EAGAIN; }
                const n = Math.min(1010, c);
                accepted.push(data.subarray(0, n));
                staged = data.subarray(n);
                return n;
            }
            if (op === 3) {
                put(d, status, 4096, 0, 0, 0, 0, 48000, 0);
                if (status === 3) status = 4;
                return 0;
            }
            if (op === 4) { assert.equal(status,1); status = 3; return 0; }
            if (op === 5) { drained = status === 4; pcm = false; return 0; }
        }
        assert.fail("unexpected service " + sid + "/" + op);
    }

    const env = {
        strlen: p => memory.indexOf(0,p) - p,
        strcmp: (a,b) => Number(string(a) !== string(b)),
        strncmp: (a,b,n) => Number(string(a).slice(0,n) !== string(b).slice(0,n)),
        strchr: (p,c) => { const pos = memory.indexOf(c,p); return pos >= p && pos <= memory.indexOf(0,p) ? pos : 0; }
    };
    for (const name of ["sys", "net", "media", "storage", "gfx", "hw"]) env["aster_" + name + "_call"] = call;
    const app = new WebAssembly.Instance(moduleWasm, {env}).exports;
    const memory = Buffer.from(app.memory.buffer), event = (app.__aster_event_slot ?? app.__heap_base).value;
    function send(type, ...data) {
        put(event, 56, 1, type, 0, time, 0, ...data);
        app.aster_app_event(event);
    }
    function tick(count = 1, ms = 22) {
        for (let i = 0; i < count; ++i) {
            time = (time + ms) >>> 0;
            send(1);
        }
    }
    function tap(x = 120) { send(2,x,402,1,0); send(2,x,402,3,0); }
    function ready() {
        tap();
        tick(4);
        assert.equal(memory.indexOf("TEST_ONLY"), -1, "clear the handshake token after open");
        assert.deepEqual(sent[0], {type: "hello", version: 1, transport: "websocket",
            audio_params: {format: "opus", sample_rate: 16000, channels: 1, frame_duration: 60}});
        send(2,120,402,1,0); // a touch begun before hello cannot activate the microphone
        queue.push({...hello, audio_params: {...hello.audio_params, sample_rate: options.output || 24000}});
        tick();
        send(2,120,402,3,0);
        tick();
        assert.match(frames.at(-1), /开始说话/);
        assert.equal(media, 0);
    }
    function record() {
        ready();
        send(4,28,1);
        send(4,28,1);
        send(4,28,0);
        tick(5);
        assert.ok(mic);
        tap();
        tick(14);
        assert.ok(!mic);
        assert.deepEqual(sent[1], {type: "listen", state: "start", mode: "manual", session_id: "test-session"});
        assert.deepEqual(sent.at(-1), {type:"listen", state:"stop", session_id:"test-session"});
        assert.equal(sent.filter(Buffer.isBuffer).length, 3);
    }
    function stop() {
        app.aster_app_stop();
        app.aster_app_destroy();
        assert.ok(!socket && !mic && !pcm);
        assert.doesNotMatch(logs.join(" "), /TEST_ONLY|voice\.invalid|fixture|test-session|秘密/);
        assert.doesNotMatch(frames.join(" "), /TEST_ONLY|fixture|test-session/);
    }
    assert.equal(app.aster_app_init(), 0);
    app.aster_app_start();
    tick(2);
    assert.equal(net + media, 0);
    assert.equal(memory.indexOf("TEST_ONLY"), -1, "no cached token while offline");
    assert.ok(logs.some(s => s.includes(options.query ? "offline FAIL" : "offline PASS")));
    return {tick, tap, ready, record, stop, app, logs, sent, queue, frames, accepted,
        get opened() { return {socket, mic, pcm, drained, net, media}; }};
}

for (const bad of [null, "", "x".repeat(1800), profile.replace("wss:", "ws:"),
    profile.replace("TEST_ONLY", "invalid\r\nExtra:bad"), profile.replace("/v1", "/v1?secret"),
    profile.replace("token=", "token=\0"), profile.replace("/v1", ":65536/v1"),
    profile.replace("voice", "user@voice"), profile.replace("voice", "bad%40voice"),
    profile.replace("TEST_ONLY", "x".repeat(513)), profile + "more"]) {
    const m = machine(bad);
    m.tap(); m.tick(4);
    assert.equal(m.opened.net + m.opened.media, 0);
    assert.match(m.frames.at(-1), /重新自检/);
    m.stop();
}
for (const options of [{query: -3}, {network: -25}, {network: -28}, {network: -4}]) {
    const m = machine(profile, options);
    m.tap(); m.tick(4);
    assert.equal(m.opened.media, 0);
    assert.ok(!m.opened.socket);
    m.stop();
}
console.log("PASS offline boot, profile validation, no implicit I/O, network and service failures");

for (const options of [{retry:true}, {rate:44100, output:48000}, {rate:16000, channels:1, output:16000}]) {
    const m = machine(profile, options);
    m.record();
    m.queue.push({type:"stt",text:"秘密"}, {type:"tts",state:"start"},
        '{"type":"tts","state":"sentence_start","text":"\\u4f60好\\ud83d\\udc4b"}',
        ...m.sent.filter(Buffer.isBuffer), {type:"tts",state:"stop"});
    m.tick(64);
    assert.ok(m.frames.some(s => s.includes("你好👋")));
    assert.ok(m.opened.drained && !m.opened.pcm);
    const data = Buffer.concat(m.accepted);
    assert.equal(data.length, (options.output || 24000) * 0.18 * 2);
    assert.ok(data.some(b => b !== 0));
    assert.ok(m.logs.some(s => s.includes("tx=3 rx=3")));
    m.tap(372); m.tick(3);
    assert.ok(!m.opened.socket);
    m.stop();
}
console.log("PASS WSS headers, session, manual listen, Opus loopback, partial capture and short writes");

for (const payload of [
    '{"type":"hello","transport":"websocket","type":"hello"}',
    {type:"hello",nested:{transport:"websocket"}},
    {...hello, session_id:'bad"id'}, {...hello, audio_params:{format:"mp3"}},
    {...hello, version:3}, '{"type":"hello","session_id":"\\ud800"}',
    '{"type":"hello","transport":"websocket"}garbage', {type:"alert"}]) {
    const m = machine();
    m.tap(); m.tick(3); m.queue.push(payload); m.tick(2);
    assert.ok(!m.opened.socket && !m.opened.media);
    m.stop();
}
{
    const m = machine();
    m.tap(); m.tick(3); m.tick(1,11000);
    assert.ok(!m.opened.socket && m.logs.at(-1).includes("rc=-8"));
    m.stop();
}
{
    const m = machine(profile,{mic:-5});
    m.ready(); m.tap(); m.tick(2);
    assert.ok(!m.opened.socket && !m.opened.mic);
    m.stop();
}
{
    const m = machine();
    m.ready(); m.tap(); m.tick(2);
    m.app.aster_app_pause(); m.app.aster_app_resume(); m.tick(3);
    assert.ok(!m.opened.mic && !m.opened.socket);
    m.stop();
}
{
    const m = machine();
    m.ready(); m.tap(); m.tick(1); m.tick(1,30001); m.tick(10);
    assert.ok(!m.opened.mic && m.sent.at(-1).state === "stop");
    m.stop();
}
{
    const m = machine(profile,{retry:true});
    m.record(); m.queue.push({type:"tts",state:"start"}, m.sent[2]); m.tick(2);
    assert.ok(m.opened.pcm);
    m.tap(); m.tick(6);
    assert.equal(m.sent.at(-1).type,"abort");
    assert.ok(!m.opened.socket && !m.opened.pcm && !m.opened.drained);
    m.stop();
}
{
    const m = machine();
    m.record(); m.queue.push({type:"tts",state:"start",session_id:"wrong"}); m.tick();
    assert.ok(!m.opened.socket && !m.opened.pcm);
    m.stop();
}
console.log("PASS malformed messages, rollover timeout, busy, pause, 30 s stop, abort, wrong session");

{
    const options = {};
    const m = machine(profile, options);
    m.ready();
    m.queue.push({type:"system",command:"reboot"}, {type:"mcp",payload:{type:"tts",state:"start"}});
    m.tick(3);
    assert.ok(m.opened.socket && !m.opened.media);
    m.tap(); m.tick(2);
    options.failed = -23;
    m.tick(2);
    assert.ok(!m.opened.socket && !m.opened.mic);
    m.stop();
}
for (const options of [{pcm:-4}, {stall:true}, {empty:true}]) {
    const m = machine(profile, options);
    m.record();
    m.queue.push({type:"tts",state:"start"}, options.empty ? Buffer.alloc(0) : m.sent[2]);
    m.tick(5); m.tick(1,10001);
    assert.ok(!m.opened.socket && !m.opened.pcm);
    m.stop();
}
console.log("PASS no remote controls, secret clearing, capture disconnect, PCM denial and stall");
