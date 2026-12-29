'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {review, summary, pattern, lethality, radius} = require('../../Tools/Analytics/combat.js');
const html = fs.readFileSync(process.argv[2],'utf8');
const script = html.split('<script>')[1].split('</script>')[0];
new Function(script); // Check the assembled page for syntax and name collisions.
const data = JSON.parse(script.split('const data = ')[1].split(';\n')[0]);
const {AK, M4, Glock} = data.guns;
assert.equal(lethality(AK,20,true,true).shots,1);
assert.equal(lethality(M4,20,true,true).shots,2);
assert.equal(lethality(AK,20,false,true).ms,300);
assert.equal(lethality(AK,80,true,true).shots,2);
assert.equal(lethality(Glock,5,true,false).shots,1);
assert.ok(Math.abs(radius(AK,20,0)-4.88693)<.0001);
for (const gun of Object.values(data.guns)) {
    const kicks=pattern(gun);
    assert.equal(kicks.length,gun.magazine);
    assert.deepEqual(kicks[0],gun.pattern[0]);
    assert.ok(kicks.flat().every(Number.isFinite));
    const n=gun.pattern.length;
    if(n<kicks.length) assert.ok(Math.abs(kicks[n][1]-kicks[n-1][1]-gun.pattern[n-6][1])<1e-6);
}
const line=(event,id,time,fields='',player=1)=>
    'LogTemp: Display: OPERATOR_SHOT v=2 event='+event+' player='+player+' id='+id+' time='+time+' '+fields;
const client=[
    line('predicted',65535,5,'target=4 speed=123.5'),
    line('predicted',0,6,'target=5'),
    line('predicted',1,7,'target=-1'),
    line('confirmed',0,6.04,'kill=1'),
    line('predicted',65535,7200,'target=3'),
    line('predicted',22,7,'target=9')
];
const server=[
    line('server',65535,107200,'target=3 damage=0'),
    line('server',65535,100000,'target=4 damage=41'),
    line('present',65535,107200,'target=3'),
    line('present',65535,100000,'target=-1'),
    line('server',0,100001,'target=6 damage=85 bone=head point=1,2,3 kill=1'),
    line('rejected',1,100002,'reason="state or ammo"'),
    line('server',0,100003,'target=-1 damage=0',2)
];
const result=review([client.join('\r\n'),server.join('\n'),server[0],line('server',65536,20),
    line('predicted',4,3,'time=0'),'OPERATOR_SHOT predicted id=20','other log output']);
assert.equal(result.invalid,3);
assert.equal(result.duplicates,1);
assert.deepEqual(summary(result.rows),{hits:2,resolved:4,rejections:1,pairs:3,disagreements:1,
    poses:2,changed:1,unconfirmed:0});
assert.equal(result.rows.find(r=>r.state==='Rejected').d.reason,'state or ammo');
assert.equal(result.rows.find(r=>r.id===22).state,'Unresolved');
assert.equal(result.rows.find(r=>r.s?.time===100000).p.time,5);
assert.equal(review([server[0],server[1],client[0]]).ambiguous,1);
assert.equal(summary(review([server[1]]).rows).unconfirmed,1);
assert.equal(review([line('present',20,80,'target=3')]).rows.length,0);
assert.equal(review([line('server',42,10,'target=9')]).rows[0].state,'Unknown');
assert.equal(review([line('confirmed',44,13)]).rows.length,0);
console.log('COMBAT: weapon defaults, recoil loop, damage, v2 joins, ID reuse and incomplete logs passed');

// Exercise the actual offline page logic without a browser dependency.
const controls = {};
const documentStub = {
    getElementById(id) {
        return controls[id] ??= {replaceChildren() {}, setAttribute() {}};
    }
};
new Function('document', 'Option', script)(documentStub, function() {});
assert.equal(controls.plotTitle.textContent, 'Speed from rest');
assert.match(controls.insight.textContent, /227 ms versus 328 ms/);
for (const profile of Object.keys(data.profiles)) {
    controls.profile.value = profile;
    for (const hz of data.rates) {
        controls.hz.value = hz;
        controls.model.onchange();
        assert.match(controls.plot.innerHTML, /<polyline/);
        assert.doesNotMatch(controls.plot.innerHTML, /NaN|undefined/);
    }
}
controls.weapons.onclick();
assert.equal(controls.plotTitle.textContent, 'Vertical recoil demand');
