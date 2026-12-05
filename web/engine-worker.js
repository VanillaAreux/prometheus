let modulePromise=null;
async function loadEngine(){
 if(modulePromise)return modulePromise;
 modulePromise=(async()=>{
  try{
   importScripts("./prometheus.js");
   const factory=self.createPrometheusModule;
   if(typeof factory!=="function")throw Error("WASM loader did not expose createPrometheusModule");
   const mod=await factory({locateFile:f=>new URL(f,self.location.href).href});
   for(const fn of ["prometheus_bestmove","prometheus_evaluate","prometheus_nodes"])if(!mod._[fn]&&!mod["_"+fn])throw Error("Missing engine export: "+fn);
   return mod;
  }catch(e){modulePromise=null;throw e;}
 })();
 return modulePromise;
}
self.onmessage=async({data})=>{
 if(data.type==="init"){
  try{await loadEngine();postMessage({type:"ready",id:data.id});}
  catch(e){postMessage({type:"error",id:data.id,error:String(e?.stack||e)});}
  return;
 }
 try{
  const m=await loadEngine();
  const bestmove=m.ccall("prometheus_bestmove","string",["string","number"],[data.fen,data.depth]);
  const evaluation=m.ccall("prometheus_evaluate","number",["string"],[data.fen]);
  const nodes=m.ccall("prometheus_nodes","number",[],[]);
  postMessage({type:"result",id:data.id,bestmove,evaluation,nodes,depth:data.depth});
 }catch(e){postMessage({type:"error",id:data.id,error:String(e?.stack||e)});}
};