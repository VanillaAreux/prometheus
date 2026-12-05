import { Chess } from "chess.js";
const $=id=>document.getElementById(id),game=new Chess();
const pieceUrl=p=>"https://lichess1.org/assets/piece/cburnett/"+p.color+p.type.toUpperCase()+".svg";
const worker=new Worker("./engine-worker.js");
let seq=0,pending=new Map(),mode="human",human="w",depth=4,selected=null,targets=[],flip=false,last=null,busy=false,timer=0,engineReady=false,premove=null,moveAnim=null,tournament=null;
worker.onmessage=e=>{if(e.data.type==="ready"){engineReady=true;$("engineStatus").textContent="ENGINE READY";$("analysis").textContent="Prometheus engine loaded. You can play.";schedule();return;}if(e.data.type==="error"){const cb=pending.get(e.data.id);if(cb){pending.delete(e.data.id);cb({error:e.data.error});}$("engineStatus").textContent="ENGINE ERROR";$("analysis").textContent="Engine startup failed: "+e.data.error;return;}const cb=pending.get(e.data.id);if(cb){pending.delete(e.data.id);cb(e.data);}};
worker.onerror=e=>{$("engineStatus").textContent="ENGINE UNAVAILABLE";$("analysis").textContent="The board is ready, but the engine could not start: "+(e.message||"worker error");};
const search=(d=depth)=>new Promise(resolve=>{const id=++seq;pending.set(id,resolve);worker.postMessage({id,fen:game.fen(),depth:d});});
function status(){if(game.isCheckmate())return "Checkmate — "+(game.turn()==="w"?"Black":"White")+" wins";if(game.isStalemate())return "Draw — stalemate";if(game.isThreefoldRepetition())return "Draw — repetition";if(game.isInsufficientMaterial())return "Draw — insufficient material";if(game.isDraw())return "Draw";return (game.turn()==="w"?"White":"Black")+" to move"+(game.isCheck()?" · Check":"");}
function render(){const el=$("board");if(!el)return;el.replaceChildren();const fs=flip?"hgfedcba":"abcdefgh",rs=flip?"12345678":"87654321",matrix=game.board();for(const r of rs)for(const f of fs){const rank=Number(r),file="abcdefgh".indexOf(f),s=f+r,p=matrix[8-rank][file],b=document.createElement("button");b.type="button";b.setAttribute("aria-label",s+(p?" "+(p.color==="w"?"white ":"black ")+p.type:""));b.className="sq "+((file+8-rank)%2===0?"light":"dark");if(selected===s)b.classList.add("sel");if(last&&(last.from===s||last.to===s))b.classList.add("last");if(moveAnim&&(moveAnim.from===s||moveAnim.to===s))b.classList.add("move-animate");if(premove&&(premove.from===s||premove.to===s))b.classList.add("premove");if(p){const q=document.createElement("img");q.className="piece "+p.color;q.alt=(p.color==="w"?"White ":"Black ")+p.type;q.draggable=false;q.src=pieceUrl(p);b.append(q);}if($("legal").checked&&targets.includes(s)){const dot=document.createElement("i");dot.className=p?"capture":"dot";b.append(dot);}if((!flip&&f==="a")||(flip&&f==="h")){const c=document.createElement("span");c.className="coord rank";c.textContent=r;b.append(c);}if((!flip&&r==="1")||(flip&&r==="8")){const c=document.createElement("span");c.className="coord file";c.textContent=f;b.append(c);}b.onclick=()=>click(s);b.draggable=!!p&&p.color===game.turn()&&(mode==="analysis"||(mode==="human"&&game.turn()===human));b.ondragstart=e=>{if(!b.draggable){e.preventDefault();return;}selected=s;targets=game.moves({square:s,verbose:true}).map(m=>m.to);e.dataTransfer.setData("text/plain",s);e.dataTransfer.effectAllowed="move";};b.ondragover=e=>{if(selected)e.preventDefault();};b.ondrop=e=>{e.preventDefault();const from=e.dataTransfer.getData("text/plain")||selected;if(from){const opts=game.moves({square:from,verbose:true}).filter(m=>m.to===s);if(opts.length){if(opts.some(m=>m.flags.includes("p")))promote(from,s);else move({from,to:s});}}};b.ondragend=()=>{selected=null;targets=[];render();};el.append(b);} $("status").textContent=status();$("info").textContent=busy?"Prometheus is thinking…":mode==="analysis"?"Analysis board":mode==="duel"?"Engine match":game.turn()===human?"Your turn":"Engine turn";$("moveNo").textContent="MOVE "+String(Math.floor(game.history().length/2)+1).padStart(2,"0");$("modeLabel").textContent=mode==="duel"?"ENGINE VS ENGINE":mode==="analysis"?"ANALYSIS BOARD":"PLAYER VS ENGINE";$("undo").disabled=!game.history().length||busy;const h=game.history(),list=$("moves");list.replaceChildren();if(!h.length){list.textContent="No moves yet";return;}for(let i=0;i<h.length;i+=2){const row=document.createElement("div");row.className="move";const n=document.createElement("span");n.className="move-number";n.textContent=String(i/2+1).padStart(2,"0");const w=document.createElement("b");w.textContent=h[i];const bl=document.createElement("b");bl.textContent=h[i+1]||"…";row.append(n,w,bl);list.append(row);}}
function click(s){if(game.isGameOver()||mode==="duel")return;if(busy||(mode==="human"&&game.turn()!==human)){if(mode==="human"&&busy&&game.turn()!==human){if(selected){premove={from:selected,to:s};selected=null;targets=[];}else if(game.get(s)?.color===human){selected=s;targets=[];}render();}return;}const p=game.get(s);if(selected){const ms=game.moves({square:selected,verbose:true}).filter(m=>m.to===s);if(ms.length){if(ms.some(m=>m.flags.includes("p"))){promote(selected,s);return;}move({from:selected,to:s});return;}}if(p&&p.color===game.turn()){selected=s;targets=game.moves({square:s,verbose:true}).map(m=>m.to);render();}else{selected=null;targets=[];render();}}
function promote(from,to){$("promos").replaceChildren();for(const q of ["q","r","b","n"]){const b=document.createElement("button");b.type="button";b.textContent=({q:"♕",r:"♖",b:"♗",n:"♘"})[q];b.onclick=()=>{$("promotion").classList.add("hidden");move({from,to,promotion:q});};$("promos").append(b);} $("promotion").classList.remove("hidden");}
$("cancel").onclick=()=>$("promotion").classList.add("hidden");
function move(m){try{const x=game.move(m);if(!x)return;last={from:x.from,to:x.to};moveAnim={from:x.from,to:x.to};selected=null;targets=[];render();setTimeout(()=>{moveAnim=null;render();},260);if(game.isGameOver())finishHumanTournamentGame();else schedule();}catch(e){console.warn(e);}}
function schedule(){clearTimeout(timer);if(game.isGameOver()||mode==="analysis"||!engineReady)return;if(mode==="duel"||(mode==="human"&&game.turn()!==human))if(mode!=="duel"||$("autoplay").checked)timer=setTimeout(bot,mode==="duel"?450:180);}
function result(r){const v=r.evaluation/100,t=(v>=0?"+":"")+v.toFixed(2);$("eval").textContent=t;$("score").textContent=t;$("nodes").textContent=Number(r.nodes).toLocaleString();$("depthLabel").textContent="DEPTH "+r.depth;$("analysis").textContent="Depth "+r.depth+" · "+Number(r.nodes).toLocaleString()+" nodes · best move "+(r.bestmove||"none")+". ";}
async function bot(){if(busy||game.isGameOver()||!engineReady)return;busy=true;render();const r=await search();busy=false;if(r.error){$("analysis").textContent=r.error;render();return;}result(r);if(r.bestmove&&r.bestmove!=="0000"){const u=r.bestmove;try{const x=game.move({from:u.slice(0,2),to:u.slice(2,4),promotion:u[4]});if(x){last={from:x.from,to:x.to};moveAnim={from:x.from,to:x.to};if(premove&&game.turn()===human){const pm=premove;premove=null;try{const px=game.move({from:pm.from,to:pm.to,promotion:"q"});if(px)last={from:px.from,to:px.to};}catch{} }}}catch(e){console.error(e);}}render();schedule();}
async function hint(){if(busy||game.isGameOver()||!engineReady){$("analysis").textContent="The engine is still loading.";return;}busy=true;render();const r=await search();busy=false;if(r.error){$("analysis").textContent=r.error;}else{result(r);if(r.bestmove&&r.bestmove!=="0000"){selected=r.bestmove.slice(0,2);targets=[r.bestmove.slice(2,4)];}}render();}
function start(){clearTimeout(timer);premove=null;tournament=null;game.reset();selected=null;targets=[];last=null;busy=false;mode=$("mode").value;human=$("color").value;depth=Number($("depth").value);$("analysis").textContent="New game ready.";render();schedule();}
$("new").onclick=start;$("start").onclick=start;$("undo").onclick=()=>{if(busy)return;game.undo();if(mode==="human"&&game.history().length)game.undo();selected=null;targets=[];last=null;render();};$("flip").onclick=()=>{flip=!flip;render();};$("hint").onclick=hint;$("legal").onchange=render;$("depth").onchange=()=>depth=Number($("depth").value);$("mode").onchange=()=>{$("color").disabled=$("mode").value==="duel";};$("autoplay").onchange=()=>{if(mode==="duel")schedule();};$("boardStyle").onchange=()=>{document.documentElement.dataset.board=$("boardStyle").value;};$("pgn").onclick=async()=>{try{await navigator.clipboard.writeText(game.pgn());$("pgn").textContent="COPIED";}catch{$("pgn").textContent="COPY FAILED";}};

async function createTournament(){
 if(!engineReady){$("tourneyStatus").textContent="Wait for Prometheus to finish loading.";return;}
 clearTimeout(timer);const count=Number($("tourneyBots").value),humanEvent=$("tourneyFormat").value==="human";
 const names=Array.from({length:count},(_,i)=>"Prometheus "+(i+1));if(humanEvent)names.unshift("You");
 const standings=names.map(name=>({name,points:0,w:0,d:0,l:0}));
 const games=[];for(let i=0;i<names.length;i++)for(let j=i+1;j<names.length;j++)games.push([i,j]);
 tournament={names,standings,games,index:0,humanEvent,active:false};
 $("tourneyStatus").textContent="Tournament created · "+names.length+" entrants · "+games.length+" games.";
 renderStandings();
 if(humanEvent){tournament.games=games.filter(([a,b])=>a===0);tournament.index=0;startHumanTournamentPairing();return;}
 runTournamentGame();
}

function startHumanTournamentPairing(){
 if(!tournament)return;
 if(tournament.index>=tournament.games.length){$("tourneyStatus").textContent="Human tournament games complete. Standings are shown above.";return;}
 const [a,b]=tournament.games[tournament.index];game.reset();mode="human";human="w";$("mode").value="human";$("color").value="w";$("analysis").textContent="Tournament match "+(tournament.index+1)+" of "+tournament.games.length+": You vs "+tournament.names[b]+". Play as White; Prometheus plays Black.";render();schedule();
}
function finishHumanTournamentGame(){
 if(!tournament?.humanEvent||!tournament.games[tournament.index])return;
 const [a,b]=tournament.games[tournament.index];
 if(game.isDraw()){tournament.standings[a].points++;tournament.standings[b].points++;tournament.standings[a].d++;tournament.standings[b].d++;}
 else{const winner=game.turn()==="w"?b:a,loser=winner===a?b:a;tournament.standings[winner].points+=3;tournament.standings[winner].w++;tournament.standings[loser].l++;}
 tournament.index++;renderStandings();$("tourneyStatus").textContent="Recorded match result · "+tournament.index+" / "+tournament.games.length+" human games.";
 startHumanTournamentPairing();
}
\nfunction renderStandings(){
 const el=$("standings");el.replaceChildren();if(!tournament)return;
 tournament.standings.slice().sort((a,b)=>b.points-a.points).forEach((s,i)=>{const row=document.createElement("div");row.className="move";row.innerHTML="<span>"+(i+1)+".</span><b></b><span></span>";row.children[1].textContent=s.name;row.children[2].textContent=s.points+" pts";el.append(row);});
}
async function runTournamentGame(){
 if(!tournament||tournament.humanEvent)return;
 while(tournament.index<tournament.games.length){
  const [a,b]=tournament.games[tournament.index++];game.reset();let guard=0;
  while(!game.isGameOver()&&guard++<220){const r=await search(Math.min(depth,4));if(r.error||!r.bestmove||r.bestmove==="0000")break;const u=r.bestmove;try{game.move({from:u.slice(0,2),to:u.slice(2,4),promotion:u[4]||"q"});}catch{break;}}
  const result=game.isDraw()?0.5:game.turn()==="w"?0:1;
  if(result===0.5){tournament.standings[a].points+=1;tournament.standings[b].points+=1;tournament.standings[a].d++;tournament.standings[b].d++;}
  else{const winner=result===1?a:b,loser=winner===a?b:a;tournament.standings[winner].points+=3;tournament.standings[winner].w++;tournament.standings[loser].l++;}
  $("tourneyStatus").textContent="Completed "+tournament.index+" / "+tournament.games.length+" games.";renderStandings();
 }
 $("tourneyStatus").textContent="Tournament complete · final standings above.";
}
$("tourneyStart").onclick=createTournament;
\nrender();$("engineStatus").textContent="LOADING ENGINE";worker.postMessage({type:"init",id:0});setTimeout(()=>{if(!engineReady&&$("engineStatus").textContent==="LOADING ENGINE"){$("engineStatus").textContent="ENGINE SLOW TO START";$("analysis").textContent="The WebAssembly engine has not responded yet. Check that prometheus.js and prometheus.wasm are both present in this folder.";}},10000);
const themeButton=$("themeToggle");function setTheme(theme){document.documentElement.dataset.theme=theme;themeButton.textContent=theme==="dark"?"LIGHT MODE":"DARK MODE";}setTheme("dark");themeButton.onclick=()=>setTheme(document.documentElement.dataset.theme==="dark"?"light":"dark");
