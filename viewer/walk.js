// The walkthroughs' mode of the viewer (DS-470, built as DS-447 v3): ds puts this file into a page only when its
// workspace writes a walkthrough, after walkplayer.js, inside the viewer's own code, and DRAWINGS beside the scene
// (every diagram as `ds render <ws> <D> -f svg` draws it). The player is walkplayer.js's, shared with the playground
// (DS-696); a sequence step hands its behaviour to the tour replay, over the map.
const WALKS=walkDecode(await unpack(PACKED));
const DRAWN=await (async()=>{try{return JSON.parse(await new Response(new Blob([Uint8Array.from(atob(DRAWINGS),c=>c.charCodeAt(0))]).stream()
  .pipeThrough(new DecompressionStream('deflate'))).text());}catch(e){return {};}})();
if(WALKS.length){
const wkPlayer=walkPlayer({replays:s=>!!TBY[s.behaviour], replay:s=>playAt(s.behaviour,0)});
wkPlayer.set(WALKS, DRAWN, (SCENE.diagrams||[]).map(d=>({name:d.name, kind:d.kind})));
// the mode's button, beside tours and requirements
const wkBtn=document.createElement('button'); wkBtn.id='walks'; wkBtn.textContent='walkthroughs'; wkBtn.title='a guided walk through the design, diagram by diagram';
const reqBtn=document.getElementById('reqs'); if(reqBtn) reqBtn.after(wkBtn); else document.body.appendChild(wkBtn);
wkBtn.onclick=()=>wkPlayer.open(0,0);
// a page opened on a walkthrough plays it: ds render <ws> WALK_X -f html, or ?walk=WALK_X&step=N
const wkQ=new URLSearchParams(location.search), wkName=wkQ.get('walk')||(FOCUS.length===1&&WALKS.find(w=>'diagram:'+w.name===FOCUS[0])?FOCUS[0].slice(8):'');
const wkK=WALKS.findIndex(w=>w.name===wkName); if(wkK>=0) wkPlayer.open(wkK,Math.max(0,(+wkQ.get('step')||1)-1));
}
