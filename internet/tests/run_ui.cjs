'use strict';
// The launcher's protocol (ORBITALS_INTERNET_UI=1): two helpers paired through their OTUI lines as the pairing page
// does, the host first given a wrong response (it must ask again), then the right one. Both must reach "OTUI started"
// and exit 0 once their guest fixture has passed. Loopback only, as run.cjs. Usage: node internet/tests/run_ui.cjs
const {spawn}=require('node:child_process'),path=require('node:path'),assert=require('node:assert/strict');
const script=path.resolve(__dirname,'../game-peer.cjs'),game=path.resolve(__dirname,'guest-runtime');
const env={...process.env,ORBITALS_P2P_TEST_LOCAL:'1',ORBITALS_INTERNET_UI:'1'};
const peers={host:spawn(process.execPath,[script,'host',game],{env}),guest:spawn(process.execPath,[script,'guest',game],{env})};
const seen={host:[],guest:[]},codes={};let wrongSent=false;
const timeout=setTimeout(()=>{console.error('timeout',seen);for(const p of Object.values(peers))p.kill();process.exit(1);},30000);
function line(role,l){
 if(!l.startsWith('OTUI '))return;
 const [,what,...rest]=l.split(' ');seen[role].push(what);const text=rest.join(' ');
 if(what==='invitation'||what==='response')codes[what]=text;
 if(role==='host'&&codes.response&&seen.host.includes('need')){
  if(!wrongSent){wrongSent=true;peers.host.stdin.write('not-a-code\n');}
  else if(seen.host.includes('bad-code')&&!codes.sent){codes.sent=1;peers.host.stdin.write(codes.response+'\n');}
 }
 if(role==='guest'&&what==='need'&&codes.invitation)peers.guest.stdin.write(codes.invitation+'\n');
 if(role==='host'&&what==='invitation'&&seen.guest.includes('need'))peers.guest.stdin.write(text+'\n');
}
for(const [role,p] of Object.entries(peers)){let buf='';p.stdout.on('data',d=>{buf+=d;let i;while((i=buf.indexOf('\n'))>=0){line(role,buf.slice(0,i));buf=buf.slice(i+1);}});p.stderr.on('data',()=>{});}
// the host may already wait for its response when the guest's arrives: retry the hand-over on each guest line
peers.guest.stdout.on('data',()=>line('host','OTUI tick'));
Promise.all(Object.values(peers).map(p=>new Promise(r=>p.on('exit',r)))).then(exits=>{
 clearTimeout(timeout);console.log(JSON.stringify(seen));
 assert.deepEqual(exits,[0,0]);
 for(const role of ['host','guest'])assert(seen[role].includes('started'),role+' did not start');
 assert(seen.host.includes('bad-code'),'the wrong response was not refused');
 console.log('UI protocol pass');
}).catch(e=>{console.error(e);process.exit(1);});
