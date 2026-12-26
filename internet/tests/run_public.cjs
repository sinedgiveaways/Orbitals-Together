'use strict';
// Public games through the launcher's protocol (ORBITALS_INTERNET_UI=1, ORBITALS_INTERNET_PUBLIC=1) and a small Nostr
// relay on loopback (ORBITALS_INTERNET_RELAYS: no network): a host lists its game with a name and a password; a
// player of the same version sees it (its name, locked), picks it with a wrong password (refused), then the right one,
// and both reach "started" with no code copied. A player of another version sees nothing; the game leaves the list
// once paired. Loopback only, as run.cjs. Usage: node internet/tests/run_public.cjs
const {spawn}=require('node:child_process'),path=require('node:path'),assert=require('node:assert/strict');
const http=require('node:http'),crypto=require('node:crypto');
const script=path.resolve(__dirname,'../game-peer.cjs'),game=path.resolve(__dirname,'guest-runtime');
// a minimal relay: REQ with kinds/#t/#p/since filters, EVENT stored when replaceable (30000-39999) and forwarded
const conns=new Set(),stored=[];
const match=(f,e)=>(!f.kinds||f.kinds.includes(e.kind))&&(!f.since||e.created_at>=f.since)&&
 Object.keys(f).filter(k=>k[0]==='#').every(k=>e.tags.some(t=>t[0]===k.slice(1)&&f[k].includes(t[1])));
function frame(text){const b=Buffer.from(text),n=b.length;const h=n<126?Buffer.from([0x81,n]):n<65536?Buffer.from([0x81,126,n>>8,n&255]):
 Buffer.concat([Buffer.from([0x81,127]),Buffer.alloc(4),Buffer.from([n>>>24,n>>16&255,n>>8&255,n&255])]);return Buffer.concat([h,b]);}
const server=http.createServer();
server.on('upgrade',(req,sock)=>{
 const acc=crypto.createHash('sha1').update(req.headers['sec-websocket-key']+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
 sock.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: '+acc+'\r\n\r\n');
 const c={subs:new Map(),send:t=>{try{sock.write(frame(t));}catch{}}};conns.add(c);let buf=Buffer.alloc(0);
 sock.on('data',d=>{buf=Buffer.concat([buf,d]);for(;;){if(buf.length<2)return;let n=buf[1]&127,o=2;if(n===126){if(buf.length<4)return;n=buf.readUInt16BE(2);o=4;}
  else if(n===127){if(buf.length<10)return;n=Number(buf.readBigUInt64BE(2));o=10;}if(buf.length<o+4+n)return;const mask=buf.subarray(o,o+4),op=buf[0]&15;
  const p=Buffer.from(buf.subarray(o+4,o+4+n));for(let i=0;i<n;i++)p[i]^=mask[i&3];buf=buf.subarray(o+4+n);
  if(op===8){conns.delete(c);sock.end();return;}if(op===1)onText(c,p.toString());}});
 sock.on('close',()=>conns.delete(c));sock.on('error',()=>{});});
function onText(c,t){const m=JSON.parse(t);
 if(m[0]==='REQ'){c.subs.set(m[1],m[2]);for(const e of stored)if(match(m[2],e))c.send(JSON.stringify(['EVENT',m[1],e]));}
 if(m[0]==='EVENT'){const e=m[1];if(e.kind>=30000&&e.kind<40000){for(let i=stored.length-1;i>=0;i--)if(stored[i].pubkey===e.pubkey&&stored[i].kind===e.kind)stored.splice(i,1);stored.push(e);}
  if(e.kind===5)for(let i=stored.length-1;i>=0;i--)if(stored[i].pubkey===e.pubkey)stored.splice(i,1);
  for(const x of conns)for(const[id,f]of x.subs)if(match(f,e))x.send(JSON.stringify(['EVENT',id,e]));c.send(JSON.stringify(['OK',e.id,true,'']));}}
const hex=s=>Buffer.from(s,'utf8').toString('hex');
server.listen(0,'127.0.0.1',()=>{
 const relay='ws://127.0.0.1:'+server.address().port;
 const env=(more)=>({...process.env,ORBITALS_P2P_TEST_LOCAL:'1',ORBITALS_INTERNET_UI:'1',ORBITALS_INTERNET_PUBLIC:'1',
  ORBITALS_INTERNET_RELAYS:relay,ORBITALS_INTERNET_GAME:'0.8-test',...more});
 const run=(role,more)=>{const p=spawn(process.execPath,[script,role,game],{env:env(more)});p.lines=[];let b='';
  p.stdout.on('data',d=>{b+=d;let i;while((i=b.indexOf('\n'))>=0){const l=b.slice(0,i);b=b.slice(i+1);if(l.startsWith('OTUI '))p.lines.push(l.slice(5));on(p,l.slice(5));}});
  p.stderr.on('data',()=>{});return p;};
 const host=run('host',{ORBITALS_INTERNET_NAME:hex('Hôte'),ORBITALS_INTERNET_PASSWORD:hex('sésame')});
 const other=run('guest',{ORBITALS_INTERNET_GAME:'0.7-test'});
 const guest=run('guest',{ORBITALS_INTERNET_NAME:hex('Ami')});
 const st={};
 function on(p,l){
  const [what,...rest]=l.split(' ');
  if(p===guest&&what==='lobby'&&!st.picked){st.picked=1;st.lobby=rest;guest.stdin.write('pick '+rest[0]+' '+hex('mauvais')+'\n');}
  if(p===guest&&what==='lobby-error'&&!st.retried){st.error=rest[0];st.retried=1;guest.stdin.write('pick '+st.lobby[0]+' '+hex('sésame')+'\n');}
  if(p===host&&what==='public-asked')st.asked=Buffer.from(rest[0],'hex').toString();
 }
 const timeout=setTimeout(()=>{console.error('timeout',host.lines,guest.lines,other.lines);for(const p of [host,guest,other])p.kill();process.exit(1);},40000);
 Promise.all([host,guest].map(p=>new Promise(r=>p.on('exit',r)))).then(exits=>{
  clearTimeout(timeout);other.kill();
  console.log(JSON.stringify({st,host:host.lines.map(l=>l.split(' ')[0]),guest:guest.lines.map(l=>l.split(' ')[0])}));
  assert.deepEqual(exits,[0,0]);
  assert(host.lines.includes('public on'),'the host did not go public');
  assert.equal(Buffer.from(st.lobby[1],'hex').toString(),'Hôte');assert.equal(st.lobby[2],'1');   // its name, locked
  assert.equal(st.error,'wrong-password');assert.equal(st.asked,'Ami');
  for(const p of [host,guest])assert(p.lines.includes('started'),'did not start');
  assert(!guest.lines.some(l=>l.startsWith('response ')),'the player was given a code to copy');
  assert(!other.lines.some(l=>l.startsWith('lobby ')),'another version saw the game');
  assert(!stored.some(e=>e.kind===30078&&!JSON.parse(e.content).closed),'the game is still listed');
  console.log('public games pass');server.close();process.exit(0);
 }).catch(e=>{console.error(e);process.exit(1);});
});
