'use strict';
const el = id => document.getElementById(id);
const value = id => el(id).value;
const put = (id, s) => { el(id).textContent = s; };
const fmt = (v, digits=0) => Number.isFinite(v) && v >= 0 ? v.toFixed(digits) : '—';
const safe = v => String(v ?? '—').replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;');
function options(id, entries, selected) {
    el(id).replaceChildren(...entries.map(([key,label]) => new Option(label,key)));
    if (selected != null) el(id).value = selected;
}
function table(id, headers, rows, active=-1) {
    const tr = (cells, tag, match) => '<tr'+(match?' class="active"':'')+'>'+
        cells.map(cell => '<'+tag+'>'+safe(cell)+'</'+tag+'>').join('')+'</tr>';
    el(id).innerHTML = '<div class="scroll"><table><thead>'+tr(headers,'th')+'</thead><tbody>'+
        rows.map((r,i) => tr(r,'td',i===active)).join('')+'</tbody></table></div>';
}
function stats(id, values) {
    el(id).innerHTML=values.map(([label,n,unit,note],i) => '<div><small>'+safe(label)+'</small>'+
        '<strong class="'+(i===0?'gold':'')+'">'+safe(n)+' <span>'+safe(unit)+'</span></strong><small>'+
        safe(note)+'</small></div>').join('');
}
function chart(series, xmax, ymax, xlabel, ylabel, dot=false) {
    const X = x => 55+580*x/xmax, Y = y => 258-220*y/ymax;
    const label = (x,y,word,anchor) => '<text x="'+x+'" y="'+y+'" text-anchor="'+anchor+'">'+safe(word)+'</text>';
    let html = '<svg viewBox="0 0 660 300" font-size="13" fill="#a1abba" role="img" aria-label="'+
        ylabel+' by '+xlabel+'">'+label(55,17,ylabel,'start')+label(635,17,xlabel,'end');
    for(let i=0;i<=5;i++){
        const y=Y(i*ymax/5),x=X(i*xmax/5);
        html+='<path stroke="#333a44" d="M55 '+y+'H635 M'+x+' 38V258"/>';
        html+=label(45,y+4,fmt(i*ymax/5,ymax<10?1:0),'end')+label(x,281,fmt(i*xmax/5),'middle');
    }
    el('legend').innerHTML='';
    series.forEach(([name,pts],i)=>{
        const color=['#ffc565','#65cdda','#c5a5fe'][i];
        el('legend').innerHTML+='<b style="color:'+color+'">━ '+safe(name)+'</b>';
        html+='<polyline stroke="'+color+'" stroke-width="2.8" stroke-linejoin="round" fill="none" points="'+
            pts.map(([x,y])=>X(x)+','+Y(y)).join(' ')+'"/>';
        if(dot) for(const [x,y] of pts) html+='<circle r="2.5" cx="'+X(x)+'" cy="'+Y(y)+'" fill="'+color+'"/>';
    });
    el('plot').innerHTML=html+'</svg>';
}
const guns = Object.entries(data.guns).map(([k,v])=>[k,v.name]);
options('gun',guns,'M4');
options('other',guns,'AK');
options('profile',Object.keys(data.profiles).map(k=>[k,k]),data.profiles['Launch only']?'Launch only':'Baseline');
options('hz',data.rates.map(h=>[h,h+' Hz']),128);
options('distance',[5,10,15,20,30,40,50,60,80,100].map(d=>[d,d+' m']),20);
function movement(g, metres) {
    const profile=value('profile'), hz=+value('hz'), selected=data.runs[profile][value('gun')];
    const {brake:b,coast:c,jump}=selected[hz];
    const cone = row => radius(g, metres, row.samples.find(pt=>pt[0]>=199.99)[2]);
    stats('stats',[
        ['Brake to steady',fmt(b.steady),'ms','Opposite input'],
        ['Coast to steady',fmt(c.steady),'ms','Release movement'],
        ['Forward travel',fmt(b.travel,1),'cm','Peak before reversal'],
        ['Acceleration',fmt(b.top),'ms','Rest to 99% speed']
    ]);
    const starting = data.profiles[profile].startAccel > 0;
    put('plotTitle',starting ? 'Speed from rest' : 'Movement penalty');
    if(starting) {
        const speed = r => r.samples.map(a=>[a[0],a[3]]);
        const base = data.runs.Baseline[value('gun')][hz].brake;
        chart([['Baseline',speed(base)],[profile,speed(b)]],Math.max(b.samples.at(-1)[0],base.samples.at(-1)[0]),
            g.run_speed,'Elapsed · ms','Speed · cm/s');
        put('insight','At '+hz+' Hz the model reaches 99% speed in '+fmt(b.top)+' ms versus '+fmt(base.top)+
            ' ms on baseline. The solo range uses -OperatorStartTrial for the built-in comparison.');
    } else {
        const curve = r => r.samples.map(a=>[a[0],a[2]*100]);
        const series=[['Brake',curve(b)],['Coast',curve(c)]];
        if(profile!=='Baseline') series.push(['Baseline brake',curve(data.runs.Baseline[value('gun')][hz].brake)]);
        chart(series,Math.ceil(Math.max(...series.map(r=>r[1][r[1].length-1][0]))/50)*50,100,'Elapsed · ms','Penalty · %');
        put('insight','At '+metres+' m, the first sample at or after 200 ms gives a '+fmt(cone(b),1)+
            ' cm cone radius under braking versus '+fmt(cone(c),1)+' cm coasting. These are spread bounds, not hit rates.');
    }
    put('tableTitle','By update rate');
    table('comparison',['Hz','Start','Speed¹','Brake','Coast'],data.rates.map(h=>{
        const r=selected[h];return [h,fmt(r.brake.top),fmt(r.brake.threshold),fmt(r.brake.steady),fmt(r.coast.steady)];
    }),data.rates.indexOf(hz));
    put('note','Times in ms. Start measures 99% of run speed. ¹ Speed marks the first braking step at or below 12% of run speed.');
    const profiles=Object.keys(data.profiles);
    el('secondary').innerHTML='<h2>Profile comparison</h2><div id="profilesTable"></div><p id="jump"></p>';
    table('profilesTable',['Trial','Start · ms','Friction','Brake · ms','Coast · ms','Air path · cm','Landing · cm/s'],
        profiles.map(k=>{
            const p=data.profiles[k],r=data.runs[k][value('gun')][hz];
            return [k,fmt(r.brake.top),p.friction,fmt(r.brake.steady),fmt(r.coast.steady),fmt(r.jump.arc,1),fmt(r.jump.landing,1)];
        }),profiles.indexOf(profile));
    put('jump','Flat jump from '+g.run_speed+' cm/s. Apex '+fmt(jump.apex,1)+' cm, straight range '+
        fmt(jump.straight,1)+' cm. Air path measures curved travel with ideal perpendicular steering. Switching profiles here leaves the game unchanged.');
}
function weapons(g, metres) {
    const other=data.guns[value('other')];
    const body=lethality(g,metres,false,true), head=lethality(g,metres,true,true);
    stats('stats',[
        ['Armoured torso',fmt(body.damage,1),'HP',body.shots+' shots to kill'],
        ['Helmet',fmt(head.damage,1),'HP',head.shots+' shots to kill'],
        ['Ideal torso TTK',fmt(body.ms),'ms','100 HP • full armour'],
        ['First shot radius',fmt(radius(g,metres,0),1),'cm','Standing still at '+metres+' m']
    ]);
    put('plotTitle','Vertical recoil demand');
    const traces=[g,other].map(w=>[w.name,pattern(w).map((pt,i)=>[i+1,pt[1]])]);
    chart(traces,Math.ceil(Math.max(g.magazine,other.magazine)/5)*5,
        Math.ceil(Math.max(...traces.flatMap(r=>r[1].map(p=>p[1])))/5)*5,'Shot number','Total pitch · °',true);
    put('insight','Cumulative requested kick at uninterrupted cadence. Excludes spring animation, aim correction, random spread and automatic pitch recovery.');
    put('tableTitle','Weapon comparison');
    const list=[g,other];
    table('comparison',['Metric',g.name,other.name],[
        ['Price',...list.map(w=>'$'+w.price)],['Rounds / min',...list.map(w=>w.rounds_per_minute)],
        ['Magazine',...list.map(w=>w.magazine)],['Run · cm/s',...list.map(w=>w.run_speed)],
        ['Reset · ms',...list.map(w=>fmt(96000/w.rounds_per_minute+1000*w.pattern_reset))],
        ['Peak yaw¹ · °',...list.map(w=>fmt(Math.max(...pattern(w).map(p=>Math.abs(p[0]))),2))],
        ['Shot 6 · cm',...list.map(w=>fmt(radius(w,metres,0,5),1))]
    ]);
    put('note','¹ Largest absolute cumulative sideways kick. Reset includes heat grace. Shot 6 shows standing cone radius.');
    el('secondary').innerHTML='<h2>Effective range · full armour and helmet</h2><div id="ranges"></div><p>Ideal time starts on the first shot. Every bullet hits the same zone at maximum cadence. Actual accuracy and player input vary.</p>';
    const ranges=[5,10,15,20,30,40,50,60,80,100];
    table('ranges',['Range',...list.flatMap(w=>[w.name+' torso','TTK','Head hits'])],ranges.map(d=>[d+' m',...list.flatMap(w=>{
        const body=lethality(w,d,false,true);
        return [fmt(body.damage,1)+' HP',fmt(body.ms)+' ms',lethality(w,d,true,true).shots];
    })]),ranges.indexOf(metres));
}
let mode='movement';
function render() {
    for (const id of ['movement','weapons','shots']) el(id).setAttribute('aria-current',mode===id?'page':'false');
    el('model').hidden=mode==='shots';
    el('review').hidden=mode!=='shots';
    if(mode==='shots') return;
    const isMove=mode==='movement';
    el('profiles').hidden=el('rates').hidden=!isMove;
    el('compare').hidden=isMove;
    put('tag',isMove?'01  /  MOTOR SIMULATION':'02  /  ARMOURY DEFAULTS');
    put('title',isMove?'Movement recovery':'Weapon analysis');
    (isMove?movement:weapons)(data.guns[value('gun')], +value('distance'));
}
for(const tab of ['movement','weapons','shots']) el(tab).onclick=()=>{mode=tab;render();};
el('model').onchange=render;
render();

const sample = [
    'OPERATOR_SHOT v=2 event=predicted player=1 id=65535 weapon=AK time=2 speed=5 spread=0.14 recoil=0 target=4 bone=head',
    'OPERATOR_SHOT v=2 event=server player=1 id=65535 weapon=AK time=88 speed=6 spread=0.14 recoil=0 target=4 damage=100 kill=1 rewindMs=34 bone=head',
    'OPERATOR_SHOT v=2 event=present player=1 id=65535 time=88 target=-1',
    'OPERATOR_SHOT v=2 event=predicted player=1 id=0 weapon=AK time=2.11 target=5',
    'OPERATOR_SHOT v=2 event=server player=1 id=0 weapon=AK time=88.11 target=-1 damage=0',
    'OPERATOR_SHOT v=2 event=rejected player=2 id=2 weapon=M4 time=89 reason="state or ammo"',
    'OPERATOR_SHOT v=2 event=predicted player=1 id=1 weapon=AK time=2.23 target=-1'
].join('\n');
let records=[], page=0, request=0;
function detail(row) {
    const events=[row.p,row.d,row.current,row.confirmation].filter(Boolean);
    table('detail',['Event','Local s','cm/s','Spread °','Recoil','Rewind ms','Target','Bone','Point','Damage','Kill','Reason'],
        events.map(e=>[e.event,e.time,e.speed,e.spread,e.recoil,e.rewindMs,e.target,e.bone,e.point,e.damage,e.kill,e.reason]));
}
function display() {
    const rows=records.filter(r=>(!value('player') || value('player')===String(r.player)) &&
        (!value('filterGun') || value('filterGun')===r.weapon) &&
        (!value('outcome') || value('outcome')===r.state));
    const s=summary(rows);
    stats('shotStats',[
        ['Server hits',s.hits,'/ '+s.resolved,'Known outcomes'],
        ['Rejected',s.rejections,'shots','Excluded from hits'],
        ['Target mismatch',s.disagreements,'/ '+s.pairs,'Prediction vs server'],
        ['Target changed',s.changed,'/ '+s.poses,'Present vs rewind']
    ]);
    const start=page*25, subset=rows.slice(start,start+25);
    table('ledger',['Shot','Player','Weapon','Outcome','Predicted','Server','Present','HP','Confirmed','Reason'],
        subset.map(r=>[r.id+(r.repeated?' · '+r.occurrence:''),r.player,r.weapon,r.state,r.p?.target,
            r.s?.target,r.current?.target,r.s?.damage,r.confirmation?'Yes':r.state==='Hit'&&!r.repeated?'Unseen':'—',r.d?.reason]));
    const trs=el('ledger').querySelectorAll('tbody tr');
    trs.forEach((tr,i)=>{
        const button=document.createElement('button');
        button.textContent=tr.cells[0].textContent;
        tr.cells[0].replaceChildren(button);
        button.onclick=()=>{
            trs.forEach(other=>other.classList.toggle('active',other===tr));
            detail(subset[i]);
        };
        if(i===0) button.click();
    });
    if(!subset.length) put('detail','No matching shots.');
    put('coverage',(rows.length?start+1:0)+'–'+(start+subset.length)+' of '+rows.length+
        ' shots · '+s.unconfirmed+' hits without a recorded confirmation. Select a shot number for details.');
    el('prev').disabled=page===0;
    el('next').disabled=start+subset.length>=rows.length;
}
function loadLogs(files,source) {
    const result=review(files);
    records=result.rows;
    el('report').hidden=!records.length;
    const counts=result.invalid+' invalid or older events · '+result.duplicates+' duplicates · '+result.ambiguous+' unmatched or ambiguous groups excluded';
    put('message',source+' · '+(records.length?'':'No usable OPERATOR_SHOT v=2 records. ')+counts);
    for(const [id,key] of [['player','player'],['filterGun','weapon'],['outcome','state']]){
        const values=[...new Set(records.map(r=>r[key]))];
        options(id,[['','All'],...values.map(v=>[v,v])]);
    }
    page=0;
    display();
}
function clearLogs() {
    ++request;
    records=[];
    el('files').value='';
    el('report').hidden=true;
    for(const id of ['shotStats','ledger','detail','player','filterGun','outcome','coverage']) put(id,'');
    put('message','Select client and server logs together, or try the synthetic sample to explore the report.');
}
el('prev').onclick=()=>{--page;display();};
el('next').onclick=()=>{++page;display();};
for(const id of ['player','filterGun','outcome']) el(id).onchange=()=>{page=0;display();};
el('clear').onclick=clearLogs;
el('demo').onclick=()=>{clearLogs();loadLogs([sample],'Synthetic sample • no live data');};
el('files').onchange=async()=>{
    const files=Array.from(el('files').files);
    if(!files.length) return;
    const ticket=++request;
    el('report').hidden=true;
    put('message','Reading local files…');
    try {
        const texts=await Promise.all(files.map(async f=>{
            const buf=new Uint8Array(await f.arrayBuffer());
            const encoding=buf[0]===255 && buf[1]===254?'utf-16le':'utf-8';
            return new TextDecoder(encoding).decode(buf);
        }));
        if(request===ticket) loadLogs(texts,files.length+' local file(s)');
    } catch {
        if(request===ticket) put('message','Could not read logs. Try smaller, uncompressed text files.');
    }
};
clearLogs();
