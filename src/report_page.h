// report_page.h - the HTML, CSS and JavaScript of the report dashboard (text only, no logic of the analyzer).
// The page reads the JSON that report.h embeds and draws: score cards, language chart, interactive
// dependency graph, searchable tables, finding details with reasons, the impact section and the scoring rules.
#pragma once

static const char* kPageCss = R"CSS(
:root{--bg:#f5f7fb;--panel:#fff;--text:#1b2433;--muted:#667085;--line:#e3e8f0;--accent:#4f6ef7;--soft:#eef2ff;
--good:#16a34a;--warn:#d97706;--bad:#dc2626;--py:#3b82f6;--js:#eab308;--other:#a855f7;--shadow:0 1px 3px rgba(16,24,40,.08),0 4px 16px rgba(16,24,40,.04)}
:root[data-theme=dark]{--bg:#0e1420;--panel:#161d2c;--text:#e6ebf5;--muted:#93a0b8;--line:#263146;--accent:#7c93ff;--soft:#1d2740;--shadow:0 1px 3px rgba(0,0,0,.4)}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:14px/1.5 -apple-system,"Segoe UI",Roboto,Helvetica,Arial,sans-serif}
.app{max-width:1240px;margin:0 auto;padding:22px 20px 60px}
header{display:flex;flex-wrap:wrap;gap:14px;align-items:center;justify-content:space-between;margin-bottom:16px}
header h1{margin:0;font-size:24px;letter-spacing:-.3px}
header .sub{color:var(--muted);font-size:13px}
.chips{display:flex;gap:8px;flex-wrap:wrap;margin-top:8px}
.chip{display:inline-flex;align-items:center;gap:6px;padding:3px 10px;border-radius:999px;background:var(--soft);font-size:12px;font-weight:600}
.dot{width:10px;height:10px;border-radius:50%;display:inline-block}
.btns{display:flex;gap:8px;flex-wrap:wrap}
button,select,input[type=search]{font:inherit;color:var(--text);background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:6px 12px}
button{cursor:pointer;font-weight:600}button:hover{border-color:var(--accent)}
button.on{background:var(--accent);color:#fff;border-color:var(--accent)}
nav{display:flex;gap:4px;flex-wrap:wrap;border-bottom:1px solid var(--line);margin-bottom:18px}
nav button{border:none;border-radius:8px 8px 0 0;background:none;color:var(--muted);padding:9px 14px;border-bottom:3px solid transparent}
nav button.on{color:var(--accent);border-bottom-color:var(--accent);background:var(--soft)}
nav .n{background:var(--line);border-radius:999px;font-size:11px;padding:1px 7px;margin-left:5px}
.panel{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:18px 20px;margin-bottom:16px;box-shadow:var(--shadow)}
.panel h2{margin:0 0 12px;font-size:16px}
.grid{display:grid;gap:14px}
.g2{grid-template-columns:repeat(auto-fit,minmax(340px,1fr))}
.stats{grid-template-columns:repeat(auto-fit,minmax(140px,1fr))}
.stat{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:12px 14px;box-shadow:var(--shadow)}
.stat b{display:block;font-size:24px;line-height:1.2}.stat span{color:var(--muted);font-size:11px;text-transform:uppercase;letter-spacing:.6px}
.rings{display:flex;gap:22px;flex-wrap:wrap;align-items:center}
.ring{text-align:center;font-size:12px;color:var(--muted)}.ring svg{display:block;margin:0 auto 4px}
.ring text{fill:var(--text);font-weight:700}
.bar{height:10px;border-radius:6px;background:var(--line);overflow:hidden;display:flex}
.bar i{display:block;height:100%}
.mini{display:inline-block;width:70px;height:8px;border-radius:4px;background:var(--line);vertical-align:middle;overflow:hidden;margin-right:6px}
.mini i{display:block;height:100%}
table{width:100%;border-collapse:collapse;font-size:13px}
th,td{text-align:left;padding:8px 10px;border-bottom:1px solid var(--line);vertical-align:top}
th{color:var(--muted);font-size:11px;text-transform:uppercase;letter-spacing:.5px;cursor:pointer;user-select:none;white-space:nowrap}
tr.row{cursor:pointer}tr.row:hover td{background:var(--soft)}
.link{color:var(--accent);cursor:pointer;word-break:break-all}.link:hover{text-decoration:underline}
.badge{display:inline-block;padding:1px 8px;border-radius:6px;font-size:11px;font-weight:700;color:#fff}
.HIGH{background:var(--bad)}.MEDIUM{background:var(--warn)}.LOW{background:#64748b}.strength{background:var(--good)}.risk{background:#0ea5e9}
.tools{display:flex;gap:8px;flex-wrap:wrap;margin-bottom:12px;align-items:center}
.card{border:1px solid var(--line);border-radius:10px;margin-bottom:8px;background:var(--panel)}
.card .top{display:flex;gap:10px;align-items:center;padding:10px 12px;cursor:pointer;flex-wrap:wrap}
.card .top:hover{background:var(--soft)}
.card .title{font-weight:700}.card .pts{margin-left:auto;font-weight:700}
.card .body{padding:4px 14px 12px;border-top:1px solid var(--line);display:none}.card.open .body{display:block}
.body p{margin:8px 0}.body .lbl{color:var(--muted);font-size:11px;text-transform:uppercase;letter-spacing:.5px}
pre.code{margin:6px 0;padding:8px 10px;border-radius:8px;background:var(--bg);border:1px solid var(--line);overflow-x:auto;font:12px/1.5 Consolas,Menlo,monospace;white-space:pre-wrap;word-break:break-all}
.minus{color:var(--bad)}.plus{color:var(--good)}.muted{color:var(--muted)}.small{font-size:12px}
.drawer{position:fixed;top:0;right:0;width:min(440px,100%);height:100%;background:var(--panel);border-left:1px solid var(--line);box-shadow:-8px 0 24px rgba(0,0,0,.15);padding:18px;overflow-y:auto;transform:translateX(105%);transition:transform .2s;z-index:20}
.drawer.open{transform:none}.drawer h3{margin:0 0 4px;word-break:break-all;font-size:16px}
.catrow{display:flex;align-items:center;gap:8px;margin:5px 0;font-size:12px}.catrow span:first-child{width:110px;color:var(--muted)}.catrow .mini{width:150px}
.graphbox{position:relative;border:1px solid var(--line);border-radius:12px;background:var(--panel);overflow:hidden}
.graphbox svg{display:block;width:100%;height:620px;cursor:grab;touch-action:none}
.legend{display:flex;gap:14px;flex-wrap:wrap;font-size:12px;color:var(--muted);margin-top:10px}
.legend i{display:inline-block;width:12px;height:12px;border-radius:50%;margin-right:5px;vertical-align:-2px}
.delta{font-weight:700;font-size:12px;margin-left:6px}
.est{background:var(--soft);color:var(--accent);padding:2px 8px;border-radius:6px;font-size:11px;font-weight:700;margin-left:8px}
.note{display:flex;gap:12px;padding:8px 0;border-bottom:1px solid var(--line)}.note b{min-width:130px}
.empty{padding:26px;text-align:center;color:var(--muted)}
.toast{position:fixed;bottom:18px;left:50%;transform:translateX(-50%);background:#111827;color:#fff;padding:8px 16px;border-radius:8px;z-index:30;font-size:13px}
@media print{.btns,nav,.tools,.drawer{display:none!important}.app{max-width:none;padding:0}.panel,.card{box-shadow:none;break-inside:avoid}.card .body{display:block!important}.graphbox svg{height:520px}[hidden]{display:block!important}}
)CSS";

static const char* kPageBody = R"HTML(<div class="app"><header id="hdr"></header><nav id="tabs"></nav><main id="view"></main></div><aside class="drawer" id="drawer"></aside>)HTML";

// ---------------------------------------------------------------- JavaScript, part 1: helpers, header, overview
static const char* kPageJs1 = R"JS(
(function(){'use strict';
var D=JSON.parse(document.getElementById('data').textContent);
var vs=typeof acquireVsCodeApi==='function'?acquireVsCodeApi():null;
var LC={Python:'#3b82f6',JavaScript:'#eab308',Other:'#a855f7'};
var CATS=D.categories.map(function(c){return c.name;});
function h(t,p){var e=document.createElement(t);p=p||{};for(var k in p){var v=p[k];if(v==null||v===false)continue;if(k==='class')e.className=v;else if(k==='text')e.textContent=v;else if(k==='style')e.style.cssText=v;else if(k.slice(0,2)==='on')e.addEventListener(k.slice(2),v);else e.setAttribute(k,v);}
for(var i=2;i<arguments.length;i++)add(e,arguments[i]);return e;}
function add(e,c){if(c==null||c===false)return;if(Array.isArray(c))c.forEach(function(x){add(e,x);});else e.appendChild(typeof c==='object'?c:document.createTextNode(String(c)));}
var NS='http://www.w3.org/2000/svg';
function s(t,p){var e=document.createElementNS(NS,t);p=p||{};for(var k in p){if(k==='text')e.textContent=p[k];else if(k.slice(0,2)==='on')e.addEventListener(k.slice(2),p[k]);else e.setAttribute(k,p[k]);}for(var i=2;i<arguments.length;i++)add(e,arguments[i]);return e;}
function col(v){return v>=85?'var(--good)':v>=65?'var(--warn)':'var(--bad)';}
function toast(m){var t=h('div',{class:'toast',text:m});document.body.appendChild(t);setTimeout(function(){t.remove();},2200);}
function openFile(f,l){if(vs)vs.postMessage({file:f,line:l||1});else toast('Open this report inside VS Code to jump to '+f+(l?':'+l:''));}
function fileLink(f,l){return h('span',{class:'link',onclick:function(e){e.stopPropagation();openFile(f,l);}},f+(l?':'+l:''));}
function chip(lang){return h('span',{class:'chip'},h('i',{class:'dot',style:'background:'+(LC[lang]||'#999')}),lang);}
function ring(v,label,size){size=size||84;var r=size/2-7,c=2*Math.PI*r;return h('div',{class:'ring'},s('svg',{width:size,height:size,viewBox:'0 0 '+size+' '+size},
s('circle',{cx:size/2,cy:size/2,r:r,fill:'none',stroke:'var(--line)','stroke-width':7}),
s('circle',{cx:size/2,cy:size/2,r:r,fill:'none',stroke:col(v),'stroke-width':7,'stroke-linecap':'round','stroke-dasharray':(c*v/100)+' '+c,transform:'rotate(-90 '+size/2+' '+size/2+')'}),
s('text',{x:size/2,y:size/2+5,'text-anchor':'middle','font-size':size/3.6,text:v})),label);}
function mini(v){return h('span',{class:'mini'},h('i',{style:'width:'+v+'%;background:'+col(v)}));}
function fileByPath(p){return D.files.find(function(f){return f.path===p;});}
function unique(a){return a.filter(function(x,i){return a.indexOf(x)===i;});}

var state={tab:'overview'};
var TABS=[['overview','Overview'],['graph','Dependency Graph'],['files','Files'],['dead','Dead Code'],['weak','Weaknesses'],['strong','Strengths'],['sugg','Suggestions'],['impact','Impact'],['how','How scoring works']];
var W=D.findings.filter(function(f){return f.kind==='weakness';});
var ST=D.findings.filter(function(f){return f.kind==='strength';});
function count(t){return t==='dead'?D.dead.length:t==='weak'?W.length:t==='strong'?ST.length:t==='files'?D.files.length:null;}

function header(){var hd=document.getElementById('hdr');hd.innerHTML='';
hd.appendChild(h('div',{},h('h1',{text:'Code Project Analyzer'}),h('div',{class:'sub',text:D.project+'  \u00b7  '+D.generated}),
h('div',{class:'chips'},D.languages.map(function(l){return h('span',{class:'chip'},h('i',{class:'dot',style:'background:'+LC[l.name]}),l.name+': '+l.files+' file'+(l.files===1?'':'s'));}))));
hd.appendChild(h('div',{class:'btns'},
h('button',{text:'Dark / light',onclick:function(){var r=document.documentElement;r.setAttribute('data-theme',r.getAttribute('data-theme')==='dark'?'light':'dark');}}),
h('button',{text:'Export JSON',onclick:function(){var b=new Blob([JSON.stringify(D,null,1)],{type:'application/json'});var a=h('a',{href:URL.createObjectURL(b),download:'report.json'});document.body.appendChild(a);a.click();a.remove();}}),
h('button',{text:'Save as PDF',onclick:function(){if(vs){toast('Open report.html in a browser, then use Save as PDF');return;}window.print();}})));}

function tabs(){var n=document.getElementById('tabs');n.innerHTML='';TABS.forEach(function(t){var c=count(t[0]);n.appendChild(h('button',{class:state.tab===t[0]?'on':'',onclick:function(){state.tab=t[0];render();}},t[1],c==null?null:h('span',{class:'n',text:c})));});}

function langBar(){var tot=0;D.languages.forEach(function(l){tot+=l.lines;});
return h('div',{},h('div',{class:'bar'},D.languages.filter(function(l){return l.lines>0;}).map(function(l){return h('i',{style:'width:'+(100*l.lines/tot)+'%;background:'+LC[l.name],title:l.name});})),
h('div',{class:'legend'},D.languages.map(function(l){return h('span',{},h('i',{style:'background:'+LC[l.name]}),l.name==='Other'?l.files+' other files ('+l.used+' used by code)':l.name+': '+l.files+' files, '+l.lines+' lines ('+Math.round(100*l.lines/Math.max(tot,1))+'%)');})));}

function overview(){var v=h('div',{});var sm=D.summary;
v.appendChild(h('div',{class:'panel'},h('h2',{text:'Project score'}),h('div',{class:'rings'},ring(sm.score,'Overall',120),D.categories.map(function(c){return ring(c.score,c.name,84);}))));
v.appendChild(h('div',{class:'grid stats',style:'margin-bottom:16px'},[['Files',sm.files],['Lines',sm.lines],['Functions',sm.functions],['Classes',sm.classes],['Dependencies',sm.dependencies],['Circular groups',sm.cycles],['Dead code items',sm.deadItems],['Weaknesses',sm.weaknesses],['Strengths',sm.strengths]].map(function(x){return h('div',{class:'stat'},h('b',{text:x[1]}),h('span',{text:x[0]}));})));
v.appendChild(h('div',{class:'panel'},h('h2',{text:'Languages in this project'}),langBar()));
var worst=D.files.slice().sort(function(a,b){return a.score-b.score;}).slice(0,6);
var byRule={};W.forEach(function(f){var r=byRule[f.rule]||(byRule[f.rule]={title:f.title,n:0,pts:0});r.n++;r.pts+=f.points;});
var rules=Object.keys(byRule).map(function(k){return byRule[k];}).sort(function(a,b){return b.pts-a.pts;}).slice(0,8);var mx=rules.length?rules[0].pts:1;
v.appendChild(h('div',{class:'grid g2'},
h('div',{class:'panel'},h('h2',{text:'Files that need the most attention'}),h('table',{},worst.map(function(f){return h('tr',{class:'row',onclick:function(){drawer(f.path);}},h('td',{},chip(f.lang)),h('td',{class:'link',text:f.path}),h('td',{},mini(f.score),f.score));}))),
h('div',{class:'panel'},h('h2',{text:'Most costly problems'}),rules.length?rules.map(function(r){return h('div',{style:'margin:8px 0'},h('div',{class:'small'},r.title+' \u00d7'+r.n+'  ',h('span',{class:'minus',text:'\u2212'+r.pts+' pts'})),h('div',{class:'bar'},h('i',{style:'width:'+(100*r.pts/mx)+'%;background:var(--bad)'})));}):h('div',{class:'empty',text:'No weaknesses found.'}))));
v.appendChild(h('div',{class:'panel'},h('h2',{text:'Limits of this analysis'}),h('ul',{},D.limits.map(function(l){return h('li',{text:l});}))));
return v;}
)JS";

// ---------------------------------------------------------------- JavaScript, part 2: tables, findings, impact, scoring, drawer
static const char* kPageJs2 = R"JS(
function sortable(cols,rows,opts){opts=opts||{};var st={k:opts.sort||0,d:opts.dir||-1,q:''};var box=h('div',{});var body=h('div',{});
var search=h('input',{type:'search',placeholder:'Search...',oninput:function(){st.q=this.value.toLowerCase();draw();}});
function draw(){body.innerHTML='';var rs=rows.filter(function(r){return !st.q||r.key.toLowerCase().indexOf(st.q)>=0;});
var c=cols[st.k];rs.sort(function(a,b){var x=c.val(a.o),y=c.val(b.o);return (x<y?-1:x>y?1:0)*st.d;});
if(!rs.length){body.appendChild(h('div',{class:'empty',text:'Nothing to show.'}));return;}
body.appendChild(h('table',{},h('tr',{},cols.map(function(cc,i){return h('th',{text:cc.name+(st.k===i?(st.d>0?' \u25b2':' \u25bc'):''),onclick:function(){if(st.k===i)st.d=-st.d;else{st.k=i;st.d=-1;}draw();}});})),
rs.slice(0,opts.max||400).map(function(r){return h('tr',{class:'row',onclick:function(){opts.click&&opts.click(r.o);}},cols.map(function(cc){return h('td',{},cc.cell(r.o));}));})));
if(rs.length>(opts.max||400))body.appendChild(h('div',{class:'muted small',text:'Showing the first '+(opts.max||400)+' of '+rs.length+' rows. Use search to narrow down.'}));}
box.appendChild(h('div',{class:'tools'},search,opts.extra||null,h('span',{class:'muted small',text:rows.length+' rows'})));box.appendChild(body);draw();return box;}

function filesTab(){var rows=D.files.map(function(f){return{o:f,key:f.path+' '+f.lang+' '+f.rating};});
return h('div',{class:'panel'},h('h2',{text:'Every analysed file'}),sortable([
{name:'File',val:function(f){return f.path;},cell:function(f){return h('span',{class:'link',text:f.path});}},
{name:'Language',val:function(f){return f.lang;},cell:function(f){return chip(f.lang);}},
{name:'Lines',val:function(f){return f.lines;},cell:function(f){return f.lines;}},
{name:'Score',val:function(f){return f.score;},cell:function(f){return [mini(f.score),f.score];}},
{name:'Rating',val:function(f){return f.rating;},cell:function(f){return f.rating;}},
{name:'Uses',val:function(f){return f.dependsOn.length;},cell:function(f){return f.dependsOn.length;}},
{name:'Used by',val:function(f){return f.usedBy.length;},cell:function(f){return f.usedBy.length;}},
{name:'Issues',val:function(f){return issues(f.path);},cell:function(f){return issues(f.path);}}],rows,{sort:3,dir:1,click:function(f){drawer(f.path);}}));}
function issues(p){return W.filter(function(f){return f.file===p;}).length;}

var KINDCOL={function:'#3b82f6',method:'#6366f1',class:'#14b8a6','import':'#f59e0b',unreachable:'#ef4444',file:'#64748b'};
function deadTab(){var kind='all',lang='all';var wrap=h('div',{class:'panel'},h('h2',{text:'Dead code: code that is never used or never runs'}));var holder=h('div',{});
function draw(){holder.innerHTML='';var rows=D.dead.filter(function(d){return(kind==='all'||d.kind===kind)&&(lang==='all'||d.lang===lang);}).map(function(d){return{o:d,key:d.name+' '+d.file+' '+d.reason+' '+d.kind};});
var ks=['all'].concat(unique(D.dead.map(function(d){return d.kind;}))),ls=['all'].concat(unique(D.dead.map(function(d){return d.lang;})));
var extra=[h('select',{onchange:function(){kind=this.value;draw();}},ks.map(function(k){return h('option',{value:k,selected:k===kind?'selected':null,text:k==='all'?'All kinds':k});})),h('select',{onchange:function(){lang=this.value;draw();}},ls.map(function(k){return h('option',{value:k,selected:k===lang?'selected':null,text:k==='all'?'All languages':k});}))];
holder.appendChild(sortable([{name:'Kind',val:function(d){return d.kind;},cell:function(d){return h('span',{class:'badge',style:'background:'+(KINDCOL[d.kind]||'#64748b'),text:d.kind});}},
{name:'Name',val:function(d){return d.name;},cell:function(d){return d.name;}},{name:'Where',val:function(d){return d.file;},cell:function(d){return fileLink(d.file,d.line);}},
{name:'Language',val:function(d){return d.lang;},cell:function(d){return chip(d.lang);}},{name:'Why it is dead',val:function(d){return d.reason;},cell:function(d){return d.reason;}}],rows,{sort:2,dir:1,click:function(d){openFile(d.file,d.line);},extra:extra}));}
draw();wrap.appendChild(holder);if(!D.dead.length)wrap.appendChild(h('div',{class:'empty',text:'No dead code found.'}));return wrap;}

function findingCard(f){var pts=f.kind==='strength'?h('span',{class:'pts plus',text:'+'+f.points}):h('span',{class:'pts minus',text:'\u2212'+f.points});
var card=h('div',{class:'card'});var top=h('div',{class:'top',onclick:function(){card.classList.toggle('open');}},
h('span',{class:'badge '+(f.kind==='weakness'?f.severity:f.kind),text:f.kind==='weakness'?f.severity:f.kind}),h('span',{class:'title',text:f.title}),
f.file!=='(project)'?fileLink(f.file,f.line):h('span',{class:'muted',text:'whole project'}),h('span',{class:'chip',text:f.category}),pts);
card.appendChild(top);
card.appendChild(h('div',{class:'body'},h('p',{text:f.message}),h('div',{class:'lbl',text:'Why it matters'}),h('p',{text:f.why}),
f.evidence?[h('div',{class:'lbl',text:'Evidence (line '+f.line+')'}),h('pre',{class:'code',text:f.evidence})]:null,
f.suggestion?[h('div',{class:'lbl',text:'Suggested fix'}),h('p',{text:f.suggestion})]:null,
h('div',{class:'lbl',text:'Rule'}),h('p',{class:'small muted',text:f.rule+' \u00b7 '+f.category+' \u00b7 '+(f.kind==='strength'?'credit +':'costs ')+f.points+' point(s) in the '+f.category+' score'})));return card;}

function findingsTab(list,title,kind){var f={sev:'all',lang:'all',cat:'all',q:''};var wrap=h('div',{class:'panel'},h('h2',{text:title}));var holder=h('div',{});var shown=80;
function draw(){holder.innerHTML='';var rs=list.filter(function(x){return(f.sev==='all'||x.severity===f.sev)&&(f.lang==='all'||x.lang===f.lang)&&(f.cat==='all'||x.category===f.cat)&&(!f.q||(x.file+' '+x.title+' '+x.message).toLowerCase().indexOf(f.q)>=0);}).sort(function(a,b){return b.points-a.points;});
if(!rs.length)holder.appendChild(h('div',{class:'empty',text:'Nothing matches.'}));rs.slice(0,shown).forEach(function(x){holder.appendChild(findingCard(x));});
if(rs.length>shown)holder.appendChild(h('button',{text:'Show more ('+(rs.length-shown)+' left)',onclick:function(){shown+=100;draw();}}));}
function sel(key,vals,all){return h('select',{onchange:function(){f[key]=this.value;shown=80;draw();}},['all'].concat(vals).map(function(v){return h('option',{value:v,text:v==='all'?all:v});}));}
var tools=h('div',{class:'tools'},h('input',{type:'search',placeholder:'Search...',oninput:function(){f.q=this.value.toLowerCase();shown=80;draw();}}),
kind==='weakness'?sel('sev',['HIGH','MEDIUM','LOW'],'All severities'):null,sel('lang',unique(list.map(function(x){return x.lang;})),'All languages'),sel('cat',CATS,'All categories'));
wrap.appendChild(tools);wrap.appendChild(holder);draw();return wrap;}

function suggTab(){var g={};W.forEach(function(f){var r=g[f.rule]||(g[f.rule]={title:f.title,sugg:f.suggestion,cat:f.category,pts:0,items:[]});r.pts+=f.points;r.items.push(f);});
var keys=Object.keys(g).sort(function(a,b){return g[b].pts-g[a].pts;});var wrap=h('div',{class:'panel'},h('h2',{text:'Suggestions, biggest score gain first'}));
if(!keys.length)wrap.appendChild(h('div',{class:'empty',text:'No suggestions: nothing to fix.'}));
keys.forEach(function(k){var r=g[k];var card=h('div',{class:'card'});card.appendChild(h('div',{class:'top',onclick:function(){card.classList.toggle('open');}},h('span',{class:'title',text:r.title}),h('span',{class:'chip',text:r.cat}),h('span',{class:'muted small',text:r.items.length+' place(s)'}),h('span',{class:'pts plus',text:'up to +'+r.pts+' pts'})));
card.appendChild(h('div',{class:'body'},h('p',{text:r.sugg}),h('div',{class:'lbl',text:'Where'}),h('div',{},r.items.slice(0,40).map(function(x){return h('div',{},fileLink(x.file,x.line),'  ',h('span',{class:'muted small',text:x.message}));})),r.items.length>40?h('div',{class:'muted small',text:'...and '+(r.items.length-40)+' more'}):null));wrap.appendChild(card);});return wrap;}

function delta(a,b,up){var d=Math.round((b-a)*10)/10;if(!d)return h('span',{class:'delta muted',text:'\u00b10'});var good=up?d>0:d<0;return h('span',{class:'delta '+(good?'plus':'minus'),text:(d>0?'+':'')+d});}
function impactTab(){var I=D.impact;var v=h('div',{});
v.appendChild(h('div',{class:'panel'},h('h2',{},'If you apply the suggestions',h('span',{class:'est',text:'ESTIMATED'})),
h('p',{class:'muted',text:'"After clean-up" removes every dead-code item (this is checked by re-scanning a cleaned copy, see tests/verify_impact.py). "Best case" also assumes every weakness is fixed, so it is an upper limit, not a promise.'}),
h('table',{},h('tr',{},['Measure','Now','After clean-up','Best case'].map(function(x){return h('th',{text:x});})),
I.rows.map(function(r){var up=r.unit==='/100';return h('tr',{},h('td',{text:r.label}),h('td',{text:r.now+' '+(up?'':r.unit)}),h('td',{},r.safe+' '+(up?'':r.unit),delta(r.now,r.safe,up)),h('td',{},r.best+' '+(up?'':r.unit),delta(r.now,r.best,up)));}))));
v.appendChild(h('div',{class:'panel'},h('h2',{text:'What this means'}),I.notes.map(function(n){return h('div',{class:'note'},h('b',{text:n.area}),h('span',{text:n.message}));})));return v;}

function howTab(){var v=h('div',{});
v.appendChild(h('div',{class:'panel'},h('h2',{text:'How the scores are calculated'}),h('ol',{},
h('li',{text:'Every rule that fires creates a finding. A weakness costs points (by severity); a strength gives a small credit.'}),
h('li',{text:'A file starts at 100 in each of 5 categories: '+CATS.join(', ')+'.'}),
h('li',{text:'Category score = 100 \u2212 points lost + credits, kept between 0 and 100. One rule can cost a file at most 15 points, so one repeated problem cannot ruin everything.'}),
h('li',{text:'File score = average of its 5 category scores. Rating: 85+ Good, 65\u201384 Fair, below 65 Needs work.'}),
h('li',{text:'Project category score = average of the file scores, each file weighted by its number of code lines. Project-wide findings (circular dependencies) are subtracted from the structure score.'}),
h('li',{text:'Overall project score = average of the 5 category scores.'})),
h('p',{class:'muted',text:'Click any finding in Weaknesses or Strengths to see the rule, the evidence line, why it matters and the suggested fix.'})));
var rows=D.rules.map(function(r){return{o:r,key:r.id+' '+r.title+' '+r.category};});
v.appendChild(h('div',{class:'panel'},h('h2',{text:'Every rule and its points'}),sortable([{name:'Rule',val:function(r){return r.title;},cell:function(r){return h('b',{text:r.title});}},{name:'Id',val:function(r){return r.id;},cell:function(r){return r.id;}},
{name:'Category',val:function(r){return r.category;},cell:function(r){return r.category;}},{name:'Low',val:function(r){return r.low;},cell:function(r){return r.low;}},{name:'Medium',val:function(r){return r.med;},cell:function(r){return r.med;}},{name:'High',val:function(r){return r.high;},cell:function(r){return r.high;}},
{name:'Why it matters',val:function(r){return r.why;},cell:function(r){return r.why;}}],rows,{sort:0,dir:1})));return v;}

function drawer(path){var d=document.getElementById('drawer');var f=fileByPath(path);if(!f){d.classList.remove('open');return;}d.innerHTML='';
function list(paths){return h('div',{},paths.length?paths.map(function(p){return h('div',{},h('span',{class:'link',onclick:function(){drawer(p);},text:p}));}):h('div',{class:'muted small',text:'none'}));}
d.appendChild(h('div',{style:'display:flex;justify-content:space-between;align-items:start'},h('h3',{text:f.path}),h('button',{text:'Close',onclick:function(){d.classList.remove('open');}})));
d.appendChild(h('div',{style:'margin:8px 0'},chip(f.lang),' ',h('span',{class:'muted small',text:f.lines+' lines \u00b7 '+f.functions+' functions \u00b7 '+f.classes+' classes'+(f.entry?' \u00b7 entry point':'')+(f.test?' \u00b7 test file':'')})));
d.appendChild(h('div',{class:'rings',style:'margin:10px 0'},ring(f.score,f.rating,96)));
CATS.forEach(function(c,i){d.appendChild(h('div',{class:'catrow'},h('span',{text:c}),mini(f.cats[i]),f.cats[i]));});
d.appendChild(h('p',{},h('button',{text:'Open in editor',onclick:function(){openFile(f.path,1);}})));
d.appendChild(h('div',{class:'lbl muted small',text:'USES ('+f.dependsOn.length+')'}));d.appendChild(list(f.dependsOn));
d.appendChild(h('div',{class:'lbl muted small',style:'margin-top:10px',text:'USED BY ('+f.usedBy.length+')'}));d.appendChild(list(f.usedBy));
var fs=D.findings.filter(function(x){return x.file===path;}).sort(function(a,b){return b.points-a.points;});
d.appendChild(h('div',{class:'lbl muted small',style:'margin:12px 0 6px',text:'FINDINGS ('+fs.length+')'}));fs.forEach(function(x){d.appendChild(findingCard(x));});
var dd=D.dead.filter(function(x){return x.file===path;});
if(dd.length){d.appendChild(h('div',{class:'lbl muted small',style:'margin:12px 0 6px',text:'DEAD CODE ('+dd.length+')'}));dd.forEach(function(x){d.appendChild(h('div',{class:'small'},h('span',{class:'badge',style:'background:'+(KINDCOL[x.kind]||'#64748b'),text:x.kind}),' ',x.name,' ',fileLink(x.file,x.line)));});}
d.classList.add('open');}
)JS";

// ---------------------------------------------------------------- JavaScript, part 3: dependency graph, start-up
static const char* kPageJs3 = R"JS(
var GM=null;
function graphModel(){if(GM)return GM;var ns=[],idx={},es=[];
D.files.forEach(function(f){idx[f.path]=ns.length;ns.push({id:f.path,type:'file',lang:f.lang,f:f,deg:0});});
D.resources.forEach(function(r){idx['res:'+r.path]=ns.length;ns.push({id:r.path,type:'res',lang:'Other',r:r,deg:0});});
D.files.forEach(function(f){f.dependsOn.forEach(function(p){var t=fileByPath(p);es.push({a:idx[f.path],b:idx[p],cyc:f.cycle>=0&&t&&f.cycle===t.cycle});});});
D.resources.forEach(function(r){r.usedBy.forEach(function(p){es.push({a:idx[p],b:idx['res:'+r.path],res:true});});});
es.forEach(function(e){ns[e.a].deg++;ns[e.b].deg++;});
var conn=ns.filter(function(n){return n.deg>0;}).sort(function(a,b){return b.deg-a.deg;});var hidden=Math.max(0,conn.length-250);conn=conn.slice(0,250);
var keep={};conn.forEach(function(n){keep[ns.indexOf(n)]=1;});es=es.filter(function(e){return keep[e.a]&&keep[e.b];});
var iso=ns.filter(function(n){return n.deg===0;});
// force layout for the connected files
var n=conn.length,k=Math.sqrt(900*520/Math.max(n,1))*0.85;
conn.forEach(function(v,i){var a=i*2.399963,r=18*Math.sqrt(i+1);v.x=500+Math.cos(a)*r*2.2;v.y=310+Math.sin(a)*r*1.4;v.i=ns.indexOf(v);});
var pos={};conn.forEach(function(v,i){pos[v.i]=i;});
for(var it=0;it<260;it++){var t=50*(1-it/260)+1;var dx=conn.map(function(){return 0;}),dy=dx.slice();
for(var i=0;i<n;i++)for(var j=i+1;j<n;j++){var ax=conn[i].x-conn[j].x,ay=conn[i].y-conn[j].y,d2=ax*ax+ay*ay;if(d2<1)d2=1;var d=Math.sqrt(d2),f=k*k/d2;dx[i]+=ax*f;dy[i]+=ay*f;dx[j]-=ax*f;dy[j]-=ay*f;}
es.forEach(function(e){var i=pos[e.a],j=pos[e.b],ax=conn[i].x-conn[j].x,ay=conn[i].y-conn[j].y,d=Math.sqrt(ax*ax+ay*ay)+.01,f=d/k;dx[i]-=ax*f;dy[i]-=ay*f;dx[j]+=ax*f;dy[j]+=ay*f;});
for(var m=0;m<n;m++){dx[m]-=(conn[m].x-500)*.03;dy[m]-=(conn[m].y-310)*.03;var l=Math.sqrt(dx[m]*dx[m]+dy[m]*dy[m])+.01,c=Math.min(l,t)/l;conn[m].x+=dx[m]*c;conn[m].y+=dy[m]*c;}}
if(n){var x0=1e9,x1=-1e9,y0=1e9,y1=-1e9;conn.forEach(function(v){x0=Math.min(x0,v.x);x1=Math.max(x1,v.x);y0=Math.min(y0,v.y);y1=Math.max(y1,v.y);});
conn.forEach(function(v){v.x=50+(v.x-x0)/Math.max(x1-x0,1)*900;v.y=40+(v.y-y0)/Math.max(y1-y0,1)*480;});}
iso.forEach(function(v,i){v.x=50+(i%22)*42;v.y=560+Math.floor(i/22)*24;});
var all=conn.concat(iso),remap={};all.forEach(function(v,i){remap[ns.indexOf(v)]=i;});es.forEach(function(e){e.a=remap[e.a];e.b=remap[e.b];});
GM={ns:all,es:es,hidden:hidden,nconn:conn.length,niso:iso.length};return GM;}
function nodeColor(n){return LC[n.lang]||'#999';}
function nodeR(n){return 5+Math.min(11,Math.sqrt(n.deg)*2.6);}

function graphTab(){var M=graphModel();var wrap=h('div',{});var opt={Python:true,JavaScript:true,Other:true,iso:false,labels:true,q:'',sel:null};
var svg=s('svg',{viewBox:'0 0 1000 640'});var defs=s('defs',{});[['ar','#94a3b8'],['arr','#dc2626'],['arp','#a855f7']].forEach(function(m){defs.appendChild(s('marker',{id:m[0],viewBox:'0 0 10 10',refX:9,refY:5,markerWidth:7,markerHeight:7,orient:'auto'},s('path',{d:'M0,0L10,5L0,10z',fill:m[1]})));});svg.appendChild(defs);
var vp=s('g',{});svg.appendChild(vp);var view={x:0,y:0,k:1};function apply(){vp.setAttribute('transform','translate('+view.x+','+view.y+') scale('+view.k+')');}
var edgeEls=[],nodeEls=[];
M.es.forEach(function(e){var a=M.ns[e.a],b=M.ns[e.b];var l=s('line',{stroke:e.cyc?'#dc2626':e.res?'#a855f7':'#94a3b8','stroke-width':e.cyc?2:1.2,'stroke-dasharray':e.res?'4 3':null,'marker-end':'url(#'+(e.cyc?'arr':e.res?'arp':'ar')+')',opacity:.75});if(!e.res&&!e.cyc)l.removeAttribute('stroke-dasharray');if(!e.res)l.removeAttribute('stroke-dasharray');vp.appendChild(l);edgeEls.push(l);});
function place(){M.es.forEach(function(e,i){var a=M.ns[e.a],b=M.ns[e.b],dx=b.x-a.x,dy=b.y-a.y,d=Math.sqrt(dx*dx+dy*dy)||1,ra=nodeR(a),rb=nodeR(b)+3,l=edgeEls[i];l.setAttribute('x1',a.x+dx/d*ra);l.setAttribute('y1',a.y+dy/d*ra);l.setAttribute('x2',b.x-dx/d*rb);l.setAttribute('y2',b.y-dy/d*rb);});
M.ns.forEach(function(n,i){nodeEls[i].setAttribute('transform','translate('+n.x+','+n.y+')');});}
M.ns.forEach(function(n){var dead=n.type==='file'&&n.f.deadFile;var g=s('g',{style:'cursor:pointer'},s('title',{text:n.id+(n.type==='res'?' (file of another language, used by '+n.r.usedBy.length+' file(s))':'  \u2014  score '+n.f.score+(dead?', unused file':''))}),
n.type==='res'?s('rect',{x:-nodeR(n),y:-nodeR(n),width:nodeR(n)*2,height:nodeR(n)*2,rx:2,fill:nodeColor(n),'fill-opacity':.25,stroke:nodeColor(n),'stroke-width':1.8,'stroke-dasharray':'4 2'}):
s('circle',{r:nodeR(n),fill:nodeColor(n),'fill-opacity':dead?.25:.85,stroke:dead?'#64748b':nodeColor(n),'stroke-width':dead?2:1,'stroke-dasharray':dead?'3 2':null}),
s('text',{y:-nodeR(n)-4,'text-anchor':'middle','font-size':10,fill:'currentColor',style:'pointer-events:none;fill:var(--text)',text:n.id.split('/').pop()}));
g.addEventListener('mousedown',function(ev){ev.stopPropagation();drag={n:n,sx:ev.clientX,sy:ev.clientY,moved:false};});vp.appendChild(g);nodeEls.push(g);});
var drag=null,pan=null;
function toSvg(ev){var r=svg.getBoundingClientRect();return{x:(ev.clientX-r.left)*1000/r.width,y:(ev.clientY-r.top)*640/r.height};}
svg.addEventListener('mousedown',function(ev){pan={sx:ev.clientX,sy:ev.clientY,x:view.x,y:view.y};});
window.addEventListener('mousemove',function(ev){if(drag){if(Math.abs(ev.clientX-drag.sx)+Math.abs(ev.clientY-drag.sy)>4)drag.moved=true;if(drag.moved){var p=toSvg(ev);drag.n.x=(p.x-view.x)/view.k;drag.n.y=(p.y-view.y)/view.k;place();}}else if(pan){var r=svg.getBoundingClientRect();view.x=pan.x+(ev.clientX-pan.sx)*1000/r.width;view.y=pan.y+(ev.clientY-pan.sy)*640/r.height;apply();}});
window.addEventListener('mouseup',function(){if(drag&&!drag.moved)select(drag.n);drag=null;pan=null;});
svg.addEventListener('wheel',function(ev){ev.preventDefault();var p=toSvg(ev),f=ev.deltaY<0?1.15:1/1.15,k=Math.max(.3,Math.min(6,view.k*f));view.x=p.x-(p.x-view.x)*k/view.k;view.y=p.y-(p.y-view.y)*k/view.k;view.k=k;apply();},{passive:false});
function select(n){opt.sel=n;refresh();if(n.type==='file')drawer(n.id);else{var d=document.getElementById('drawer');d.innerHTML='';d.appendChild(h('div',{style:'display:flex;justify-content:space-between'},h('h3',{text:n.id}),h('button',{text:'Close',onclick:function(){d.classList.remove('open');}})));d.appendChild(h('p',{class:'muted',text:'A file of another language that code in this project uses. It is shown in the graph only; it is not analysed.'}));d.appendChild(h('div',{class:'lbl muted small',text:'USED BY'}));n.r.usedBy.forEach(function(p){d.appendChild(h('div',{},h('span',{class:'link',text:p,onclick:function(){drawer(p);}})));});d.classList.add('open');}}
function visible(n){return opt[n.type==='res'?'Other':n.lang]&&(n.deg>0||opt.iso);}
function refresh(){var nb={};if(opt.sel)M.es.forEach(function(e){if(M.ns[e.a]===opt.sel)nb[e.b]=1;if(M.ns[e.b]===opt.sel)nb[e.a]=1;});var shown=0;
M.ns.forEach(function(n,i){var v=visible(n);nodeEls[i].style.display=v?'':'none';if(v&&n.deg>0)shown++;var match=!opt.q||n.id.toLowerCase().indexOf(opt.q)>=0;var focus=!opt.sel||n===opt.sel||nb[i];nodeEls[i].style.opacity=match&&focus?1:.15;var t=nodeEls[i].lastChild;t.style.display=opt.labels||n===opt.sel||(opt.q&&match)?'':'none';});
M.es.forEach(function(e,i){var v=visible(M.ns[e.a])&&visible(M.ns[e.b]);edgeEls[i].style.display=v?'':'none';edgeEls[i].style.opacity=!opt.sel||M.ns[e.a]===opt.sel||M.ns[e.b]===opt.sel?.8:.07;});info.textContent='Showing '+shown+' connected files'+(M.hidden?' ('+M.hidden+' least-connected hidden)':'')+(opt.iso?' + '+M.niso+' unconnected':'')+'. An arrow A \u2192 B means A uses B.';}
function chk(label,key,color){return h('label',{class:'chip',style:'cursor:pointer'},h('input',{type:'checkbox',checked:opt[key]?'checked':null,onchange:function(){opt[key]=this.checked;refresh();}}),color?h('i',{class:'dot',style:'background:'+color}):null,label);}
var info=h('span',{class:'muted small'});
wrap.appendChild(h('div',{class:'panel'},h('h2',{text:'Dependency graph'}),h('div',{class:'tools'},chk('Python','Python',LC.Python),chk('JavaScript','JavaScript',LC.JavaScript),chk('Other languages','Other',LC.Other),chk('Unconnected files','iso'),chk('Labels','labels'),
h('input',{type:'search',placeholder:'Find a file...',oninput:function(){opt.q=this.value.toLowerCase();refresh();}}),h('button',{text:'Reset view',onclick:function(){view={x:0,y:0,k:1};opt.sel=null;apply();refresh();}})),
h('div',{class:'graphbox'},svg),info,
h('div',{class:'legend'},h('span',{},h('i',{style:'background:'+LC.Python}),'Python'),h('span',{},h('i',{style:'background:'+LC.JavaScript}),'JavaScript'),h('span',{},h('i',{style:'background:'+LC.Other+';border-radius:2px'}),'Other language (dependency only)'),h('span',{},h('i',{style:'background:#fff;border:2px dashed #64748b'}),'Unused file'),h('span',{style:'color:#dc2626',text:'\u2014 circular dependency'}),h('span',{text:'Bigger node = more connections. Drag nodes, scroll to zoom, click a node for details.'}))));
apply();place();refresh();return wrap;}

function render(){tabs();var v=document.getElementById('view');v.innerHTML='';
var t=state.tab;v.appendChild(t==='overview'?overview():t==='graph'?graphTab():t==='files'?filesTab():t==='dead'?deadTab():t==='weak'?findingsTab(W,'Weaknesses and how serious they are','weakness'):t==='strong'?findingsTab(ST,'Strengths: what the code does well','strength'):t==='sugg'?suggTab():t==='impact'?impactTab():howTab());}
var dark=document.body.classList.contains('vscode-dark')||document.body.classList.contains('vscode-high-contrast')||(!document.body.className&&window.matchMedia&&window.matchMedia('(prefers-color-scheme: dark)').matches);
document.documentElement.setAttribute('data-theme',dark?'dark':'light');
header();render();
if(vs){document.body.addEventListener('click',function(){});}
})();
)JS";
