'use strict';
// A private two-player Orbitals game session. No arbitrary network routing or public listener.
const rtc=require('node-datachannel'), dgram=require('node:dgram'), crypto=require('node:crypto'),zlib=require('node:zlib');
const {spawn}=require('node:child_process'), readline=require('node:readline/promises');   // lan_lobby.cjs on demand
const {stdin,stdout}=require('node:process');
const MAGIC=Buffer.from('OTI1'), HEADER=25, MAX=65507-HEADER, MAX_SLOTS=64;
const token=crypto.randomBytes(16),sock=dgram.createSocket('udp4'),ports=new Map();
let pc,dc,game,closed=false,ready=false,hostListening=false,hostTimer;
const role=process.argv[2],exe=process.argv[3],args=process.argv.slice(4);
const localTest=process.env.ORBITALS_P2P_TEST_LOCAL==='1';
function emit(type,src,dst,data=Buffer.alloc(0)) {
 const frame=Buffer.alloc(HEADER+data.length);MAGIC.copy(frame);token.copy(frame,4);frame[20]=type;frame.writeUInt16BE(src,21);frame.writeUInt16BE(dst,23);data.copy(frame,HEADER);return frame;
}
function fromLocal(b,info){
 if(info.address!=='127.0.0.1'||b.length<HEADER||b.length>65507||!b.subarray(0,4).equals(MAGIC)||!crypto.timingSafeEqual(b.subarray(4,20),token))return;
 const op=b[20],src=b.readUInt16BE(21),dst=b.readUInt16BE(23);if(!src)return;
 if(op===1 && b.length===HEADER && !dst){if(ports.has(src)&&ports.get(src)!==info.port)return;if(!ports.has(src)&&ports.size>=MAX_SLOTS)return;ports.set(src,info.port);if(role==='host'&&src===7777)announceHost();return;}
 if(ports.get(src)!==info.port)return;
 if(op===2 && b.length===HEADER&&!dst){ports.delete(src);return;}
 if(op!==3||!dst||!ready||!dc?.isOpen()||dc.bufferedAmount()>256*1024)return;
 const frame=Buffer.alloc(4+b.length-HEADER);frame.writeUInt16BE(src);frame.writeUInt16BE(dst,2);b.copy(frame,4,HEADER);
 if(frame.length<=dc.maxMessageSize())try{dc.sendMessageBinary(frame);}catch(e){console.error('P2P send:',e.message);}
}
function announceHost(){if(role==='host'&&ready&&dc?.isOpen()&&ports.has(7777))try{dc.sendMessageBinary(Buffer.alloc(4));}catch{}}
function fromPeer(b){
 if(!ready||!Buffer.isBuffer(b)||b.length<4||b.length>MAX+4)return;
 const src=b.readUInt16BE(),dst=b.readUInt16BE(2);if(role==='guest'&&b.length===4&&!src&&!dst){hostListening=true;return;}const port=ports.get(dst);
 if(!src||!port)return; // only an already registered socket in this game process
 sock.send(emit(3,src,dst,b.subarray(4)),port,'127.0.0.1',()=>{});
}
sock.on('message',fromLocal);
function bind(){return new Promise((ok,bad)=>{sock.once('error',bad);sock.bind(0,'127.0.0.1',ok);});}
const delay=ms=>new Promise(r=>setTimeout(r,ms));
function waitFor(predicate,label,ms=60000){return (async()=>{const end=Date.now()+ms;while(Date.now()<end){if(predicate())return;if(closed)throw Error('session closed');await delay(50);}throw Error(label+' timeout');})();}
function pack(obj){return zlib.deflateRawSync(Buffer.from(JSON.stringify(obj))).toString('base64url');}
function unpack(code,want){
 if(code.length>32768||!/^[A-Za-z0-9_-]+$/.test(code))throw Error('invalid invitation');
 const o=JSON.parse(zlib.inflateRawSync(Buffer.from(code,'base64url'),{maxOutputLength:65536}).toString('utf8'));
 if(o.v!==1||o.type!==want||typeof o.sdp!=='string'||o.sdp.length>60000||!/^v=0\r?\n/.test(o.sdp)||typeof o.id!=='string'||!/^[a-f0-9]{32}$/.test(o.id)||!Number.isSafeInteger(o.until)||o.until<Date.now()||o.until>Date.now()+30*60*1000)throw Error('invalid or expired invitation');
 return o;
}
let sessionId,until;
function attach(channel){if(dc&&dc!==channel){channel.close();return;}dc=channel;dc.onMessage(fromPeer);dc.onError(e=>console.error('P2P:',e));dc.onClosed(()=>{ready=false;console.log('Peer disconnected.');});}
async function gather(){await waitFor(()=>pc.localDescription()&&pc.gatheringState()==='complete','ICE gathering');const d=pc.localDescription();return pack({v:1,type:d.type,sdp:d.sdp,id:sessionId,until});}
// ORBITALS_INTERNET_UI=1 (the launcher's pairing page, launcher_internet_win.cpp): one "OTUI <what> [text]" line per
// step on stdout instead of the console prompts, codes read from stdin, a wrong code asked again, and silence once the
// game runs (the launcher has closed its end of the pipes by then).
const ui=process.env.ORBITALS_INTERNET_UI==='1';
function say(what,text=''){if(ui)stdout.write('OTUI '+what+(text?' '+String(text).replace(/[\r\n]+/g,' '):'')+'\n');}
async function ask(rl,what,prompt,want){
 for(let tries=0;;tries++){
  say('need',what);
  const code=(await rl.question(ui?'':prompt)).trim();
  try{return unpack(code,want);}catch(e){if(!ui||tries>=9)throw e;say('bad-code',e.message);}
 }
}
// ---- public games (ORBITALS_INTERNET_PUBLIC=1, the launcher's Public game and Public games): the host lists its game
// on Nostr's public relays through lan_lobby.cjs (shared with MKW Together, app "orbitals-lan"); a player of the same
// version (ORBITALS_INTERNET_GAME) asks to join, and the invitation and the response travel as messages only the two
// can read instead of being copied. ORBITALS_INTERNET_NAME: this player's name (UTF-8 in hex), shown to the other;
// ORBITALS_INTERNET_PASSWORD (host: the session's, in hex): a join request proves it knows it (an HMAC over both
// session keys), never sends it; a wrong one is refused, 10 answers a minute at most. Two players: the game leaves the
// list once a player is answered. Lines: OTUI public on, OTUI lobby <id> <name hex|-> <locked 0|1>, OTUI lobby-gone
// <id>, OTUI lobby-asked <id>, OTUI lobby-error <why>, OTUI public-asked <name hex|->; stdin (player):
// pick <id> [password hex].
const pub=process.env.ORBITALS_INTERNET_PUBLIC==='1';
const GAME=/^[A-Za-z0-9._+-]{1,40}$/.test(process.env.ORBITALS_INTERNET_GAME||'')?process.env.ORBITALS_INTERNET_GAME:'unknown';
let lobbyLib=null,lobby=null;
const L=()=>lobbyLib||(lobbyLib=require('./lan_lobby.cjs'));
const hexOk=h=>/^([0-9a-f]{2}){1,256}$/.test(h||'');
const myName=()=>hexOk(process.env.ORBITALS_INTERNET_NAME)?L().cleanName(Buffer.from(process.env.ORBITALS_INTERNET_NAME,'hex').toString('utf8')):'';
const hexName=n=>n?Buffer.from(n,'utf8').toString('hex'):'-';
const passKey=h=>hexOk(h)?crypto.createHash('sha256').update('orbitals-lan-pass|'+Buffer.from(h,'hex').toString('utf8')).digest():null;
const passProof=(k,hostKey,askerKey)=>crypto.createHmac('sha256',k).update(`orbitals-lan-pass|${hostKey}|${askerKey}`).digest('hex');
function theLobby(on){
 const relays=process.env.ORBITALS_INTERNET_RELAYS?process.env.ORBITALS_INTERNET_RELAYS.split(','):undefined;
 lobby=new (L().Lobby)(GAME,{game:()=>{},gone:()=>{},message:()=>{},trouble:w=>say('lobby-error',String(w).replace(/\s+/g,'-')),...on},relays,undefined,'orbitals-lan');
 lobby.connect();return lobby;
}
// host: the answer of the first player who asks with the right password (the invitation is the one made for codes)
function hostPublic(invitation){
 return new Promise(done=>{
  const key=passKey(process.env.ORBITALS_INTERNET_PASSWORD);let asking=null,askedAt=0,wrong=[];
  const lb=theLobby({message:(from,m,work)=>{
   if(m.type==='join'&&work){
    if(asking&&asking!==from&&Date.now()-askedAt<60000)return lb.tell(from,{type:'full'});   // one player, then the game
    if(key){
     const good=passProof(key,lb.me,from);
     if(typeof m.pass!=='string'||m.pass.length!==good.length||!crypto.timingSafeEqual(Buffer.from(m.pass),Buffer.from(good))){
      const t=Date.now();wrong=wrong.filter(x=>t-x<60000);if(wrong.length>=10)return;wrong.push(t);
      return lb.tell(from,{type:'wrong-password'});
     }
    }
    asking=from,askedAt=Date.now();
    say('public-asked',hexName(L().cleanName(m.n)));
    lb.tell(from,{type:'invite',code:invitation});
   }else if(m.type==='response'&&from===asking&&typeof m.code==='string'){
    let o;try{o=unpack(m.code,'answer');}catch{return;}
    if(o.id!==sessionId||o.until!==until)return;
    lb.unannounce();done(o);
   }
  }});
  lb.announce({friends:0,places:2,name:myName()||undefined,locked:key?true:undefined});
  say('public','on');
 });
}
// player: the public games of this version, then the invitation of the one picked (a pasted invitation works too)
async function guestPublic(rl){
 let picked=null,reply=null;
 const lb=theLobby({
  game:(id,g)=>{if(g.friends===0)say('lobby',`${id} ${hexName(g.name)} ${g.locked?1:0}`);else say('lobby-gone',id);},
  gone:id=>say('lobby-gone',id),
  message:(from,m)=>{if(from===picked&&reply)reply(m);},
 });
 lb.browse();
 for(;;){
  say('need','pick');
  const line=(await rl.question('')).trim();
  if(!line.startsWith('pick ')){try{return {offer:unpack(line,'offer')};}catch(e){say('bad-code',e.message);continue;}}
  const [,id,pw]=line.split(/\s+/);const key=lb.keyOf(id);
  if(!key){say('lobby-error','that-game-is-gone');continue;}
  const k=pw?passKey(pw):null;picked=key;
  lb.tell(key,{type:'join',n:myName()||undefined,pass:k?passProof(k,key,lb.me):undefined},L().POW);
  say('lobby-asked',id);
  const m=await new Promise(r=>{reply=r;setTimeout(()=>r(null),+process.env.ORBITALS_INTERNET_TEST_PICK_MS||20000).unref();});
  reply=null;
  if(m&&m.type==='invite'&&typeof m.code==='string'){try{return {offer:unpack(m.code,'offer'),host:key};}catch{say('lobby-error','damaged-invitation');continue;}}
  picked=null;
  if(!m){lb.forget(id);say('lobby-error','no-answer-from-that-game');}
  else say('lobby-error',m.type==='full'?'that-game-is-full':m.type==='wrong-password'?'wrong-password':'refused');
 }
}

async function main(){
 if(!['host','guest'].includes(role)||!exe)throw Error('launch from Orbitals Together');
 await bind();
 const options={iceServers:localTest?[]:['stun:stun.l.google.com:19302'],maxMessageSize:65535,...(localTest?{bindAddress:'127.0.0.1'}:{})};
 pc=new rtc.PeerConnection('orbitals-game',options);pc.onDataChannel(attach);
 pc.onStateChange(s=>{if(!ui)console.log('P2P',s);if(s==='failed'||s==='closed')closed=true;});
 const rl=readline.createInterface({input:stdin,output:stdout,terminal:!ui});
 try{
  if(!ui)console.log('Orbitals Together - LAN Internet experimental. Echangez les codes uniquement avec votre partenaire de confiance. / Exchange codes privately with your trusted partner only.');
  say('status','preparing');
  if(role==='host'){
   sessionId=crypto.randomBytes(16).toString('hex');until=Date.now()+15*60*1000;
   attach(pc.createDataChannel('orbitals-game',{unordered:true,maxRetransmits:0}));
   const invitation=await gather();
   if(ui)say('invitation',invitation);
   else{console.log('INVITATION:\n'+invitation);console.log('Envoyez cette invitation a votre partenaire. / Send the invitation privately.');}
   const pasted=(async()=>{for(;;){const a=await ask(rl,'response','Collez la reponse / Paste partner response: ','answer');
    if(a.id===sessionId&&a.until===until)return a;
    if(!ui)throw Error('response belongs to another invitation');say('bad-code','response belongs to another invitation');}})();
   // public: the first answer wins, a player's from the list or one pasted (rl closes at the end, ending the other)
   const answer=pub?await Promise.race([hostPublic(invitation),pasted]):await pasted;
   pasted.catch(()=>{});
   pc.setRemoteDescription(answer.sdp,answer.type);
  }else{
   const got=pub?await guestPublic(rl):{offer:await ask(rl,'invitation','Collez l invitation / Paste host invitation: ','offer')};
   const offer=got.offer;sessionId=offer.id;until=offer.until;pc.setRemoteDescription(offer.sdp,offer.type);
   const response=await gather();
   if(got.host)lobby.tell(got.host,{type:'response',code:response});   // from the list: no code to copy
   else if(ui)say('response',response);
   else{console.log('RESPONSE:\n'+response);console.log('Envoyez cette reponse a l hote. / Send this response privately to the host.');}
  }
  say('status','connecting');
  await waitFor(()=>dc?.isOpen(),'P2P connection',ui?15*60*1000:90000);ready=true;   // the friend may take a while to answer
  if(role==='host')hostTimer=setInterval(announceHost,500);
  else {say('status','waiting-host');if(!ui)console.log('Connected. Waiting for the host game to listen.');await waitFor(()=>hostListening,'host game listener',300000);}
  if(!ui)console.log('Connected. Starting Orbitals Together.');
 }finally{rl.close();if(lobby)await lobby.close();}   // a public game leaves the relays before the game starts
 // The normal game executable is the child. The private token never crosses the data channel.
 const env={...process.env,ORBITALS_LAN_SESSION:role==='host'?'internet-host':'internet-guest',ORBITALS_INTERNET_BRIDGE_PORT:String(sock.address().port),ORBITALS_INTERNET_BRIDGE_TOKEN:token.toString('hex'),ORBITALS_LAUNCHED:'1'};
 delete env.ORBITALS_INTERNET_UI;
 for(const k of ['PUBLIC','NAME','PASSWORD','GAME','RELAYS','TEST_PICK_MS'])delete env['ORBITALS_INTERNET_'+k];   // the helper's only
 game=spawn(exe,['--play',...args],{env,stdio:ui?'ignore':'inherit',windowsHide:false});
 if(ui){say('started');const mute=()=>{};console.log=console.error=mute;stdout.on('error',mute);process.stderr.on('error',mute);}
 await new Promise((ok,bad)=>{game.once('error',bad);game.once('exit',(code,signal)=>{console.log('Game exited',code,signal||'');if(code!==0)process.exitCode=code||1;ok();});});
}
// No relay (TURN) yet: when the direct path never opens, say what usually blocks it and what to try
main().catch(async e=>{const hint=/P2P connection|session closed/.test(e.message);say('error',hint?'no-direct':e.message);console.error('Internet session:',e.message);if(hint)console.error('Connexion directe impossible : les deux r\u00e9seaux ne se laissent pas joindre (box restrictive, 4G ou partage d IP des deux c\u00f4t\u00e9s). Essayez que l autre joueur h\u00e9berge, ou un autre r\u00e9seau. / No direct connection: neither network lets the other in (restrictive router, 4G or shared IP on both sides). Let the other player host, or try another network.');if(!localTest&&!ui){const rl=readline.createInterface({input:stdin,output:stdout});try{await rl.question('Press Enter to close.');}finally{rl.close();}}process.exitCode=1;}).finally(()=>{ready=false;clearInterval(hostTimer);ports.clear();try{dc?.close();pc?.close();sock.close();}catch{};setTimeout(()=>{rtc.cleanup();process.exit(process.exitCode||0);},200);});
