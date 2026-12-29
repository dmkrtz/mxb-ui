const fs=require('fs'),vm=require('vm'),assert=require('assert/strict');
const read=f=>fs.readFileSync((process.argv[2]||'web')+'/'+f,'utf8').replace(/^\uFEFF/,'');
for(const lang of 'en de fr fi ru es it pt'.split(' ')){
 const dict=JSON.parse(read('lang/'+lang+'.json'));
 let now=1000, sent=[];
 const w={MXB:{tr:s=>dict[s]||s},Date:{now:()=>now},setTimeout:()=>1,clearTimeout(){},chrome:{webview:{postMessage:s=>sent.push(s)}}};
 w.window=w; w.MXB.trCtx=(ctx,s)=>dict["["+ctx+"] "+s]||w.MXB.tr(s);
 for(const f of ['popup.js','notice.js','table.js','plugins-dialog.js'])vm.runInNewContext(read(f),w);
 const m=w.MXBStability, s={page:'home/main_menu',dialogs:[{name:'main_menu',visible:1}]};
 const get=()=>m.dialogs(s,[])[0];
 function update(level,alerts=1){
 const o={pages:[],stability:{version:1,session:11,mb:3000,growth:12,measured:1,level,alerts,overhaul:0,guards:8,failed:0,delegated:0}};
 m.update(11,o,()=>{});assert.equal(o.pages.length,1);
 const items=o.pages[0].items;
 const view=w.MXBPluginsDialog.build({plugins:[{id:'mxb-fixes',name:'MXB Runtime Fixes'}],desc:o,page:'stability',items});
 assert(view.items.some(i=>i.rows&&i.rows.some(r=>r._page==='stability'&&r.c[0].t===w.MXB.tr('Stability'))));
 assert(view.items.some(i=>i.text===(alerts?'':'* ')+w.MXB.tr('Memory alerts')&&!i.hidden&&!i.disabled));
 assert.equal(items.find(i=>i.id==='memory_alerts').value,!!alerts);
 if(lang!=='en')for(const k of ['Stability','Memory alerts','Memory usage','Low memory','Later','View details','Mute alerts'])assert(dict[k],k);
 }
 update(0);assert(!get());update(1);
 assert(!get());now+=2600;
 assert(!m.dialogs(s,[{modal:1}]).length);
 const dialog=get();assert(dialog.popup);
 assert(dialog.items.some(i=>i.text===(dict['Memory usage']||'Memory usage')));
 now+=700;dialog.onAct('id_cancel','click');assert(!get());
 update(2);assert(get());now+=700;get().onAct('id_cancel','click');assert(!get());
 now+=600001;get().onAct('mx_memory_details','click');now+=800;get().onAct('mx_memory_details','click');
 assert(!JSON.stringify(get()).includes('Overhaul'));
 now+=800;get().onAct('mx_memory_off','click');assert(sent[0].includes('memory_alerts'));assert(!get());
 update(1,0);assert(!get());m.clear();update(1);assert(!m.dialogs({...s,page:'race/track'},[]).length);
 console.log(lang,'pass');
}
