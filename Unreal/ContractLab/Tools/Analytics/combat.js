// Mirrors OperatorWeaponData and the head/torso armour path in OperatorCharacter.
// An ideal, full-cadence estimate. The first shot leaves at t=0.
function lethality(gun, metres, head, protectedZone) {
    const t = Math.min(1, Math.max(0, (metres * 100 - gun.falloff_start) /
        (gun.falloff_end - gun.falloff_start)));
    const raw = gun.damage * (1 + t * (gun.falloff_scale - 1)) * (head ? gun.head_scale : 1);
    let armour = protectedZone ? 100 : 0, hp = 100, shots = 0;
    while (hp > 0 && shots < gun.magazine) {
        const damage = armour > 0 ? raw * gun.pierce : raw;
        if (!head) armour = Math.max(0, Math.floor(armour - (raw - damage) * .6));
        hp = Math.fround(hp - damage);
        ++shots;
    }
    return {
        damage: protectedZone ? raw * gun.pierce : raw,
        shots: hp > 0 ? null : shots,
        ms: hp > 0 ? null : (shots - 1) * 60000 / gun.rounds_per_minute
    };
}

function radius(gun, metres, penalty, heat = 0, crouch = false) {
    const still = gun.spread_standing * (crouch ? gun.crouch_scale : 1);
    const degrees = still + Math.min(12, heat) * gun.spread_per_shot +
        (gun.spread_running - gun.spread_standing) * penalty;
    return metres * 100 * Math.tan(degrees * Math.PI / 180);
}

// Requested kick deltas, not impact coordinates or a replay of the camera spring.
function pattern(gun) {
    const n = gun.pattern.length, loop = Math.min(n, 6);
    let yaw = 0, pitch = 0;
    return Array.from({length: gun.magazine}, (_, i) => {
        const [x, y] = gun.pattern[i < n ? i : n - loop + (i - n) % loop];
        yaw += x;
        pitch += y;
        return [yaw, pitch];
    });
}

const roles = ['predicted', 'server', 'present', 'confirmed', 'rejected'];
const numeric = ['player','id','time','speed','spread','recoil','rewindMs','target','damage','kill'];
function parseEvent(line) {
    const marker = /\bOPERATOR_SHOT\s+/.exec(line);
    if (!marker) return;
    const raw = line.slice(marker.index + marker[0].length);
    const e = Object.create(null);
    // Allow quoted values or a multi-word reason. Ignore new fields.
    for (const field of raw.matchAll(/(\w+)=("[^"]*"|.*?)(?=\s+\w+=|$)/g)) {
        const [, k, v] = field;
        if (![...numeric,'event','weapon','v','reason','bone','point'].includes(k)) continue;
        if (Object.prototype.hasOwnProperty.call(e, k)) return null;
        const value = v.replace(/^"|"$/g,'').trim();
        if (numeric.includes(k)) {
            if (!/^-?(?:\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?$/i.test(value) || !Number.isFinite(+value)) return null;
            e[k] = +value;
        } else e[k] = value;
    }
    if (e.v !== '2' || !roles.includes(e.event) || !Number.isSafeInteger(e.player) ||
        e.player < 0 || !Number.isInteger(e.id) || e.id < 0 || e.id > 65535 ||
        !Number.isFinite(e.time) || (e.target != null && !Number.isInteger(e.target)) ||
        (e.kill != null && ![0,1].includes(e.kill))) return null;
    return e;
}

function review(files) {
    const groups = new Map();
    const seen = new Set();
    let invalid = 0, duplicates = 0, ambiguous = 0;
    for (const file of files) {
        for (const line of file.split(/\r?\n/)) {
            const e = parseEvent(line);
            if (e === undefined) continue;
            if (e === null) { ++invalid; continue; }
            const signature = JSON.stringify(e);
            if (seen.has(signature)) { ++duplicates; continue; }
            seen.add(signature);
            const key = e.player + '/' + e.id;
            if (!groups.has(key)) groups.set(key, Object.fromEntries(roles.map(r => [r, []])));
            groups.get(key)[e.event].push(e);
        }
    }
    const rows = [];
    for (const g of groups.values()) {
        // Sort *within* each event stream. Never subtract times across machines.
        const decisions = [...g.server, ...g.rejected].sort((a,b) => a.time - b.time);
        const predictions = g.predicted.sort((a,b) => a.time - b.time);
        const n = Math.max(decisions.length, predictions.length);
        if (!n) { ++ambiguous; continue; }
        const repeated = n > 1;
        const tied = arr => arr.some((x, i) => i && x.time === arr[i-1].time);
        if (repeated && ((decisions.length && decisions.length !== n) ||
            (predictions.length && predictions.length !== n) || tied(decisions) || tied(predictions))) {
            ++ambiguous;
            continue;
        }
        const present = g.present.sort((a,b) => a.time - b.time);
        let serverIndex = 0;
        for (let i = 0; i < n; ++i) {
            const d = decisions[i], p = predictions[i], e = d || p;
            const s = d?.event === 'server' ? d : null;
            const state = !d ? 'Unresolved' : !s ? 'Rejected' :
                s.damage > 0 ? 'Hit' : s.target === -1 ? 'Miss' :
                s.damage === 0 ? 'No damage' : 'Unknown';
            const current = s && present.length === g.server.length ? present[serverIndex] : null;
            if (s) ++serverIndex;
            // A lost unreliable confirmation never changes a server result.
            const confirmation = !repeated && g.confirmed.length === 1 ? g.confirmed[0] : null;
            rows.push({player:e.player, id:e.id, occurrence:i+1, weapon:e.weapon ?? p?.weapon ?? '—',
                state, p, s, d, current, confirmation, repeated});
        }
    }
    return {rows, invalid, duplicates, ambiguous};
}

function summary(rows) {
    const resolved = rows.filter(r => ['Hit','No damage','Miss'].includes(r.state));
    const pairs = rows.filter(r => r.s?.target != null && r.p?.target != null);
    const poses = rows.filter(r => r.s?.target != null && r.current?.target != null);
    return {
        hits:resolved.filter(r => r.state === 'Hit').length, resolved:resolved.length,
        rejections:rows.filter(r => r.state === 'Rejected').length,
        pairs:pairs.length, disagreements:pairs.filter(r => r.s.target !== r.p.target).length,
        poses:poses.length, changed:poses.filter(r => r.s.target !== r.current.target).length,
        unconfirmed:rows.filter(r => r.state === 'Hit' && !r.repeated && !r.confirmation).length
    };
}
if (typeof module !== 'undefined') module.exports = {lethality, radius, pattern, review, summary};
