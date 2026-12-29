/* MXB-UI - a notice from the plugin as a popup in the game's look (popup.js, like "Exit?"): e.g. "Restart MX Bikes" after an
 * update brought a game plugin (MXB TrackTalk) - the game loads plugins only at its start.
 *   plugin -> {"type":"notice","id":"restart","title":"...","lines":["...", ...],"restart":true}   page -> "notice\tok\t<id>"
 *   (restart: the buttons "Restart now" -> "notice\trestart\t<id>" - the game closes and starts again - and "Later")
 * Shown in the menus (home pages) until answered (the plugin sends it only there, once per game session).
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_notice", HANDLE = 0x7f00a009;
  var cur = null, rerender = function () {}, shownAt = 0;
  // after an update the page is still reloading when this notice comes: no press in the first 2.5 s (a click on "Restart now" or on the
  // menu underneath then reached a half-loaded page - 2026-12-14). Presses in that time are swallowed, not passed on.
  var LOCK_MS = 2500;
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  function dialogs(st) {
    if (!cur || !root.MXBPopup || !st || !/^home\//i.test(st.page || "")) return [];
    var btns = cur.restart ? [{ name: "mx_notice_restart", text: "Restart now" }, { name: "mx_notice_ok", text: "Later" }] : [{ name: "mx_notice_ok", text: "OK" }];
    var d = root.MXBPopup.build({ name: NAME, handle: HANDLE, title: cur.title || "MXB-UI", lines: (cur.lines || []).slice(0, 4), buttons: btns });
    d.onAct = function (name, action) {
      if (Date.now() - shownAt < LOCK_MS) return true;   // (locked: see LOCK_MS)
      if (action && action !== "click") return true;
      if (name === "mx_notice_ok") { send("notice\tok\t" + (cur.id || "")); cur = null; rerender(); }
      else if (name === "mx_notice_restart") { send("notice\trestart\t" + (cur.id || "")); cur = null; rerender(); }
      return true;
    };
    return [d];
  }
  function msg(m) {
    if (m.type !== "notice") return false;
    cur = m; shownAt = Date.now();
    if (root.MXBHoldInput) root.MXBHoldInput(LOCK_MS);   // (the whole page: also the menu under the notice - app.js)
    rerender(); setTimeout(rerender, LOCK_MS + 50); return true;
  }
  root.MXBNotice = { NAME: NAME, dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);

/* Runtime Fixes sends counters through the existing plugin description. No HTML injection. */
(function(root){
  "use strict";
  function send(m){try{root.chrome.webview.postMessage(m);}catch(e){}}
  var snap=null, handle=0, details=false, shown=0, dismissed=0, later=0, laterLevel=0, session=0, refresh=function(){};
  var wake=0, page="", entered=0;
  function t(s){ return root.MXB && root.MXB.tr ? root.MXB.tr(s) : s; }
  function valid(a){
    return a && a.version===1 && ["session","mb","growth","guards","level","alerts","overhaul","measured","failed","delegated"].every(function(k){
      return Number.isSafeInteger(a[k]) && Math.abs(a[k])<=2147483647;
    }) && a.session>0 && a.mb>=0 && a.level>=0 && a.level<=2;
  }
  function key(){return "mxb.stability."+session;}
  function schedule(ms){
    if(wake)clearTimeout(wake);
    wake=setTimeout(function(){wake=0;refresh();},ms);
  }
  function update(h,d,redraw){
    if(!d || !valid(d.stability) || !Array.isArray(d.pages)){snap=null;return;}
    var a=d.stability;
    if(session!==a.session){
      session=a.session; dismissed=0; later=0; details=false; shown=0;
      try{dismissed=Number(root.sessionStorage.getItem(key()))||0;}catch(e){}
    }
    if(!snap || a.level!==snap.level || !a.alerts){details=false;shown=0;}
    snap=a; handle=h; refresh=redraw;
    var items=[], note=function(text){items.push({type:"note",text:text});};
    note(a.mb?t("Private memory")+" · "+a.mb+" MiB":t("Memory data unavailable"));
    note(a.measured?t("Last 10 minutes")+" · "+(a.growth>0?"+":"")+a.growth+" MiB":t("Trend available after 12 minutes on track."));
    note(t("Active crash guards")+" · "+a.guards);
    if(a.failed)note(t("Failed modules")+" · "+a.failed);
    if(a.delegated)note(t("MXBFix detected. Some guards may be inactive."));
    if(a.overhaul && a.level===1)note(t("Compare a session without Graphics Overhaul."));
    items.push({type:"toggle",id:"memory_alerts",label:"Memory alerts",value:!!a.alerts,enabled:true,modified:!a.alerts});
    d.pages.push({id:"stability",label:"Stability",menu:1,items:items});
    if(a.alerts && a.level>dismissed && (!wake || a.level>laterLevel))schedule(100);
  }
  function dialogs(st,own){
    if(!snap || !snap.alerts || !snap.mb || snap.level<=dismissed || !root.MXBPopup || !st)return [];
    var now=Date.now(), p=st.page||"";
    if(p!==page){page=p;entered=now;shown=0;details=false;}
    if(!/^(home\/main_menu|(?:chat\/)?pit\/[a-z_]+_pit|pit\/time_trial)$/i.test(p))return [];
    var visible=(st.dialogs||[]).filter(function(d){return d.visible;});
    if(!visible.some(function(d){return !d.blocked && /^(main_menu|(?:idd_)?[a-z_]+_pit)$/i.test(d.name);}) ||
       visible.some(function(d){return d.popup || /confirm|connection|password|error|messagebox/i.test(d.name);}) ||
       own.some(function(d){return d.modal||d.popup||d.name==="idd_mxbui_window";})){shown=0;return [];}
    if(now<later && snap.level<=laterLevel)return [];
    if(now-entered<2500){schedule(2550-(now-entered));return [];}
    var critical=snap.level===2;
    var lines=[t(critical?"Memory is running low.":"Memory use has been rising steadily.")];
    if(critical)lines.push(t("Save your progress and restart MX Bikes."));
    if(snap.measured)lines.push(t("Last 10 minutes")+" · "+(snap.growth>0?"+":"")+snap.growth+" MiB");
    if(details){
      lines.push(t("Private memory")+" · "+snap.mb+" MiB");
      lines.push(t("Active crash guards")+" · "+snap.guards);
      if(snap.overhaul && !critical)lines.push(t("Compare a session without Graphics Overhaul."));
    }
    var btns=details?[{name:"id_ok",text:"OK"},{name:"mx_memory_off",text:t("Mute alerts")}]:
      [{name:"mx_memory_details",text:t("View details")},{name:"id_cancel",text:t("Later")},{name:"id_ok",text:"OK"}];
    var d=root.MXBPopup.build({name:"idd_mxbui_notice",handle:0x7f00a009,title:t(critical?"Low memory":"Memory usage"),lines:lines,buttons:btns});
    if(!shown)shown=now;
    d.onAct=function(name){
      if(!snap||Date.now()-shown<650)return true;
      if(name==="mx_memory_details"){details=true;shown=Date.now();refresh();return true;}
      if(name==="id_cancel"){laterLevel=snap.level;later=Date.now()+600000;schedule(600050);}
      else if(name==="id_ok"||name==="mx_memory_off"){
        dismissed=snap.level;
        try{root.sessionStorage.setItem(key(),String(dismissed));}catch(e){}
        if(name==="mx_memory_off")send("plugin\t"+handle+'\t{"type":"set","id":"memory_alerts","value":false}');
      }else return true;
      details=false;shown=0;refresh();return true;
    };
    return [d];
  }
  root.MXBStability={
    update:function(h,d,redraw){try{update(h,d,redraw);}catch(e){snap=null;}},
    clear:function(){snap=null;handle=0;},
    dialogs:function(st,own){try{return dialogs(st,own);}catch(e){snap=null;return [];}}
  };
})(window);
