'use strict';
// The public games of the Internet LAN, over Nostr's public relays (the maintainer, 25/12/2026: a directory with no
// sign-up and no server of ours). A host that makes its game public announces it; a player of the same game
// (its game id: MKW Together's lan_peer.cjs game line, Orbitals Together's version) sees it and asks to join; the
// invitation and the response then go between the two, encrypted, and the session is the helper's as with codes copied
// by hand. Shared by MKW Together (internet/lan_peer.cjs, app "mkw-lan") and Orbitals Together (internet/game-peer.cjs,
// app "orbitals-lan"): sinedgiveaways/bibliotheque-commune, edit it there.
//
// What the relays see: the announcement (its game, its free places, a key made up for this session, nothing of the
// player), and messages only the two ends can read. No address: the WebRTC codes, which carry this PC's addresses,
// travel only inside the encrypted messages. Each key lives for one session (a new one each time the helper starts).
//
// Nostr (NIP-01): an event is {id, pubkey, created_at, kind, tags, content, sig}, id the SHA-256 of
// [0, pubkey, created_at, kind, tags, content], sig its BIP-340 Schnorr signature (@noble/curves, MIT, the only
// package this needs: Node has the rest). Kinds: 30078 (NIP-78, an application's own data, replaceable: one per key
// and "d" tag) for the announcement, with an expiration (NIP-40) so a host that vanished drops off; 20078 (ephemeral:
// forwarded to whoever listens, not stored) for the messages, tagged with the receiver ("p"). A proof of work
// (NIP-13: the id's leading zero bits, POW) on announcements and join requests makes flooding the list cost.
// Every event read is checked (size, signature, work, time) before it counts. Messages: AES-256-GCM with a key from
// the two keys' ECDH (HKDF-SHA-256), a fresh 12-byte nonce each.

const crypto = require('node:crypto');

const RELAYS = ['wss://relay.damus.io', 'wss://nos.lol', 'wss://relay.primal.net', 'wss://offchain.pub'];
const ANNOUNCE = 30078, MESSAGE = 20078, DELETE = 5;
const APP = 'mkw-lan';   // the default app: MKW Together's, whose released builds use it (its tag, "d" and key info)
const POW = 12;              // about 4 000 hashes: nothing for a player, a cost for a flood
const LIFE = 150;            // seconds an announcement stays without a new one
const REFRESH = 60 * 1000;   // a public host announces again this often
const CLOSE_WAIT = 1500;     // ms a closing host waits for the relays' OK
const NAME_MAX = 16;         // a player's name: letters, marks, digits, spaces and . _ ' -, this many at most

// A player's name as the other side may show it ('' when nothing is left): the same rule on both sides
function cleanName(s) {
    if (typeof s !== 'string' || s.length > 400) return '';
    const t = s.normalize('NFC').replace(/[^\p{L}\p{M}\p{N} ._'-]/gu, '').replace(/ +/g, ' ').trim();
    return [...t].slice(0, NAME_MAX).join('').trim();
}
const MAX_EVENT = 16384;     // bytes of an event read

let noble;
function curves() { return noble || (noble = require('@noble/curves/secp256k1')); }
const hex = b => Buffer.from(b).toString('hex');
const now = () => Math.floor(Date.now() / 1000);

function eventId(e) {
    return crypto.createHash('sha256').update(JSON.stringify([0, e.pubkey, e.created_at, e.kind, e.tags, e.content])).digest('hex');
}
function zeroBits(idHex) {
    let n = 0;
    for (const c of idHex) {
        const v = parseInt(c, 16);
        if (v === 0) { n += 4; continue; }
        return n + Math.clz32(v) - 28;
    }
    return n;
}
// A signed event, with a proof of work when work bits are asked
function makeEvent(secret, kind, tags, content, work = 0) {
    const { schnorr } = curves();
    const e = { pubkey: hex(schnorr.getPublicKey(secret)), created_at: now(), kind, tags: tags.slice(), content };
    if (work) {
        const t = ['nonce', '0', String(work)];
        e.tags.push(t);
        for (let n = 0; ; n++) {
            t[1] = String(n);
            e.id = eventId(e);
            if (zeroBits(e.id) >= work) break;
        }
    } else e.id = eventId(e);
    e.sig = hex(schnorr.sign(e.id, secret));
    return e;
}
// An event read from a relay that holds: its shape, id, signature, time and (asked) work
function valid(e, work = 0) {
    try {
        if (!e || typeof e !== 'object' || JSON.stringify(e).length > MAX_EVENT) return false;
        if (!/^[0-9a-f]{64}$/.test(e.id) || !/^[0-9a-f]{64}$/.test(e.pubkey) || !/^[0-9a-f]{128}$/.test(e.sig)) return false;
        if (!Number.isSafeInteger(e.created_at) || !Number.isSafeInteger(e.kind) || typeof e.content !== 'string') return false;
        if (!Array.isArray(e.tags) || !e.tags.every(t => Array.isArray(t) && t.every(x => typeof x === 'string'))) return false;
        if (Math.abs(e.created_at - now()) > 600) return false;
        if (eventId(e) !== e.id || zeroBits(e.id) < work) return false;
        return curves().schnorr.verify(e.sig, e.id, e.pubkey);
    } catch { return false; }
}
const tag = (e, k) => (e.tags.find(t => t[0] === k) || [])[1];

// ---- the messages between two keys
function sharedKey(secret, otherHex, app = APP) {
    const { secp256k1 } = curves();
    const s = secp256k1.getSharedSecret(secret, '02' + otherHex).slice(1);   // the x of the shared point
    return Buffer.from(crypto.hkdfSync('sha256', s, app + '-v1', 'message', 32));
}
function seal(key, obj) {
    const iv = crypto.randomBytes(12), c = crypto.createCipheriv('aes-256-gcm', key, iv);
    const body = Buffer.concat([c.update(Buffer.from(JSON.stringify(obj))), c.final()]);
    return Buffer.concat([iv, c.getAuthTag(), body]).toString('base64');
}
function open(key, text) {
    const b = Buffer.from(text, 'base64');
    if (b.length < 29 || b.length > 12000) return null;
    const d = crypto.createDecipheriv('aes-256-gcm', key, b.subarray(0, 12));
    d.setAuthTag(b.subarray(12, 28));
    try { return JSON.parse(Buffer.concat([d.update(b.subarray(28)), d.final()]).toString()); } catch { return null; }
}

// ---- the relays: one WebSocket each, the same requests on all, an event counted once
class Lobby {
    // game: the helper's game id (only the same one sees the game); app: the project's name in every event ("mkw-lan",
    // "orbitals-lan"), so one project never lists the other's games; on: {game(id, info) / gone(id): a public game seen or gone; message(from, obj);
    // trouble(why)}; relays and WS for the tests
    constructor(game, on, relays = RELAYS, WS = globalThis.WebSocket, app = APP) {
        this.game = game, this.on = on, this.relays = relays, this.WS = WS, this.app = app;
        this.secret = curves().schnorr.utils.randomPrivateKey();
        this.me = hex(curves().schnorr.getPublicKey(this.secret));
        this.socks = [], this.subs = new Map(), this.seen = new Set(), this.games = new Map(), this.keys = new Map();
        this.ended = new Map();   // a closed game's id -> its closing announcement's time
        this.open = 0, this.closed = false;
    }
    connect() {
        for (const url of this.relays) this.dial(url, 0);
        this.sweep = setInterval(() => this.expire(), 5000);
        this.sweep.unref && this.sweep.unref();
        setTimeout(() => { if (!this.open && !this.closed) this.on.trouble('no public relay reachable'); }, 15000).unref();
        this.subscribe('me', { kinds: [MESSAGE], '#p': [this.me], since: now() - 30 });
    }
    dial(url, tries) {
        if (this.closed) return;
        let ws;
        try { ws = new this.WS(url); } catch { return; }
        const s = { ws, url, up: false };
        this.socks.push(s);
        ws.onopen = () => {
            s.up = true, this.open++;
            for (const [id, f] of this.subs) ws.send(JSON.stringify(['REQ', id, f]));
            if (this.last) ws.send(JSON.stringify(['EVENT', this.last]));
        };
        ws.onmessage = m => this.read(m.data);
        ws.onclose = () => {
            if (s.up) this.open--;
            this.socks = this.socks.filter(x => x !== s);
            if (!this.closed && tries < 5) setTimeout(() => this.dial(url, tries + 1), 5000 * (tries + 1)).unref();
        };
        ws.onerror = () => {};
    }
    send(frame) {
        const t = JSON.stringify(frame);
        for (const s of this.socks) if (s.up) try { s.ws.send(t); } catch {}
    }
    subscribe(id, filter) {
        this.subs.set(id, filter);
        this.send(['REQ', id, filter]);
    }
    read(text) {
        if (typeof text !== 'string' || text.length > MAX_EVENT * 2) return;
        let m;
        try { m = JSON.parse(text); } catch { return; }
        if (Array.isArray(m) && m[0] === 'OK' && this.closing && this.closing.ids.includes(m[1])) return this.closing.acked();
        if (!Array.isArray(m) || m[0] !== 'EVENT' || !this.subs.has(m[1])) return;
        const e = m[2];
        if (!e || this.seen.has(e.id)) return;
        if (e.kind === ANNOUNCE && m[1] === 'games') this.announced(e);
        else if (e.kind === MESSAGE && m[1] === 'me') this.message(e);
    }
    remember(id) {
        this.seen.add(id);
        if (this.seen.size > 4000) this.seen = new Set([...this.seen].slice(-2000));
    }

    // ---- a host: its announcement, again every minute while public
    announce(info) {
        this.info = info;
        const publish = () => {
            const closing = !this.info;
            const exp = now() + LIFE;   // a closing one too: it outlives the last open one
            this.last = makeEvent(this.secret, ANNOUNCE, [['d', this.app], ['t', this.app + ':' + this.game], ['expiration', String(exp)]],
                JSON.stringify(closing ? { v: 1, closed: true } : { v: 1, ...this.info }), POW);
            this.send(['EVENT', this.last]);
        };
        publish();
        clearInterval(this.refresh);
        if (info) (this.refresh = setInterval(publish, REFRESH)).unref && this.refresh.unref();
    }
    // The closing announcement, for the players who list the game now, and a deletion (NIP-09) of the announcements:
    // offchain.pub kept the last open one and gave it to the players who came after (the maintainer's test, 26/12/2026)
    unannounce() {
        clearInterval(this.refresh);
        if (!this.info) return [];
        this.announce(null);
        const del = makeEvent(this.secret, DELETE, [['a', `${ANNOUNCE}:${this.me}:${this.app}`], ['k', String(ANNOUNCE)]], '');
        this.send(['EVENT', del]);
        return [this.last.id, del.id];
    }

    // ---- a player: the public games of this game
    browse() { this.subscribe('games', { kinds: [ANNOUNCE], '#t': [this.app + ':' + this.game], since: now() - LIFE }); }
    announced(e) {
        if (!valid(e, POW) || tag(e, 'd') !== this.app || tag(e, 't') !== this.app + ':' + this.game || e.pubkey === this.me) return;
        this.remember(e.id);
        const exp = +tag(e, 'expiration');
        let c;
        try { c = JSON.parse(e.content); } catch { return; }
        const id = e.pubkey.slice(0, 16), had = this.games.get(id);
        if (had && had.at > e.created_at) return;   // an older announcement than the one known
        // a game closed: an older announcement of it, sent after (offchain.pub keeps both, 26/12/2026), stays out
        if (this.ended.get(id) > e.created_at) return;   // the same second: a host that turned it on again
        if (!c || c.v !== 1 || c.closed || !Number.isSafeInteger(exp) || exp <= now()) {
            if (c && c.closed) this.ended.set(id, e.created_at);
            if (this.ended.size > 2000) this.ended = new Map([...this.ended].slice(-1000));
            if (had) this.games.delete(id), this.on.gone(id);
            return;
        }
        const friends = Number.isSafeInteger(c.friends) && c.friends >= 0 && c.friends <= 11 ? c.friends : 0;
        const places = Number.isSafeInteger(c.places) && c.places >= 2 && c.places <= 12 ? c.places : 12;   // PCs, the host's too
        const name = cleanName(c.name), locked = c.locked === true;   // locked: its host asks a password
        this.games.set(id, { key: e.pubkey, at: e.created_at, exp: Math.min(exp, e.created_at + LIFE + 30), friends, places, name, locked });
        if (!had || had.friends !== friends || had.places !== places || had.name !== name || had.locked !== locked)
            this.on.game(id, { friends, places, name, locked });
    }
    expire() {
        for (const [id, g] of this.games) if (g.exp <= now()) this.games.delete(id), this.on.gone(id);
    }
    keyOf(id) { return (this.games.get(id) || {}).key; }
    forget(id) { if (this.games.delete(id)) this.on.gone(id); }   // a game that did not answer: off the list

    // ---- the messages: a join request carries work, the others ride on it
    tell(to, obj, work = 0) {
        let k = this.keys.get(to);
        if (!k) this.keys.set(to, k = sharedKey(this.secret, to, this.app));
        this.send(['EVENT', makeEvent(this.secret, MESSAGE, [['p', to]], seal(k, obj), work)]);
    }
    message(e) {
        if (tag(e, 'p') !== this.me || !valid(e)) return;
        this.remember(e.id);
        let k = this.keys.get(e.pubkey);
        if (!k) {
            if (zeroBits(e.id) < POW || this.keys.size > 200) return;   // a stranger's first message: a join request's work
            k = sharedKey(this.secret, e.pubkey, this.app);
        }
        const obj = open(k, e.content);
        if (!obj || typeof obj.type !== 'string') return;
        this.keys.set(e.pubkey, k);
        this.on.message(e.pubkey, obj, zeroBits(e.id) >= POW);
    }
    // Resolves once the relays took the closing announcement and the deletion (their OKs), at most CLOSE_WAIT ms: a relay that missed it
    // would list the game until it expires (the maintainer's test, 26/12/2026: a stopped game still listed)
    close() {
        const relays = this.socks.filter(s => s.up).length, ids = this.unannounce();
        this.closed = true;
        clearInterval(this.sweep);
        const shut = () => { for (const s of this.socks) try { s.ws.close(); } catch {} };
        if (!ids.length || !relays) return shut(), Promise.resolve();
        return new Promise(done => {
            let left = relays * ids.length;
            const end = () => { clearTimeout(t); this.closing = null; shut(); done(); };
            const t = setTimeout(end, CLOSE_WAIT);
            this.closing = { ids, acked: () => { if (--left <= 0) end(); } };
        });
    }
}

module.exports = { Lobby, CLOSE_WAIT, NAME_MAX, cleanName, POW, makeEvent, valid, zeroBits, sharedKey, seal, open, RELAYS };
