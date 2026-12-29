"""Generate inspection sheets and actual reload captures for the local build."""
import json
from pathlib import Path
import re
import subprocess as sp
import sys

root=Path(__file__).resolve().parents[2]
game=root/'build/dead_arrival'
folder=root/'build/gun-gallery'
if folder.exists() and not sys.argv[1:]:
    from datetime import datetime
    folder=folder.with_name(folder.name+'-'+datetime.now().strftime('%Y%m%d-%H%M%S'))
folder.mkdir(exist_ok=True)
rows=re.findall(r'\[weapon\.(\w+)\]\s*name\s*=\s*([^\n]+)',(root/'assets/weapons.cfg').read_text())
items=[]
for key,title in rows:
    items.append((key,title,0))
    if key=='double_barrel': items.append(('single-shell',title+' · one spent',1))

for name,title,count in items:
    if sys.argv[1:] and name not in sys.argv[1:]: continue
    key='double_barrel' if count else name
    cmd=[str(game),'--armory',key]
    print('Capturing',title,flush=True)
    still=sp.run(cmd+[str(folder/(name+'.png')),str(count)],cwd=root,stdout=sp.PIPE,check=True)
    if b'WARNING:' in still.stdout or b'ERROR:' in still.stdout:
        raise RuntimeError(still.stdout[-1600:])
    movie=folder/(name+'.mp4')
    if movie.exists(): continue
    with sp.Popen(cmd+['-',str(count)],cwd=root,stdout=sp.PIPE) as game_frames:
        sp.run(['ffmpeg','-loglevel','error','-n','-f','rawvideo','-pix_fmt','rgba',
                '-s','768x432','-framerate','30','-i','pipe:0','-c:v','libx264','-threads','4',
                '-crf','16','-preset','veryfast','-pix_fmt','yuv420p','-movflags','+faststart',str(movie)],
               stdin=game_frames.stdout,check=True)
        if game_frames.wait(): raise RuntimeError('Render failed for '+name)

sp.run([str(game),'--armory','catalog',str(folder/'overview.png')],cwd=root,stdout=sp.PIPE,check=True)
page="""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Dead Arrival • Weapon review</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;background:#0a1117;color:#e5e9e9;font:16px/1.5 system-ui;max-width:1760px}
header{padding:18px 3%;display:flex;gap:14px;align-items:center;border-bottom:1px solid #293943}
label{color:#ffb065;letter-spacing:3px;font-size:13px;font-weight:800}select,button,a{color:inherit;
background:#172633;border:1px solid #374852;border-radius:4px;padding:.56em .9em;font:inherit;cursor:pointer;text-decoration:none}
button:hover,a:hover{background:#324558}select{flex:1;min-width:0}main{padding:0 3% 3%}
section{display:grid;grid-template-columns:1fr 1.45fr;gap:20px;align-items:center}
h1{font-size:clamp(22px,3vw,48px);margin:12px 0 0;letter-spacing:-.03em}
p{color:#a7bac5;margin:6px 0 20px}video,img{width:100%;display:block}
video{max-height:42vh;background:#05090c}#sheet{padding:0;display:block;margin-top:22px;cursor:zoom-in}
small{font-variant-numeric:tabular-nums;color:#ffb065}a{display:inline-block;margin-top:4px}
@media(max-width:850px){section{display:block}header{flex-wrap:wrap}label{width:100%}video{margin-top:16px}}
</style>
<header><label for="pick">DEAD ARRIVAL</label><button id="prev" aria-label="Previous">←</button>
<select id="pick"></select><button id="next" aria-label="Next">→</button></header>
<main><section><div><small id="counter"></small><h1></h1>
<p>In-engine inspection • Side, hip and sights<br>Six reload frames show loaded rounds and reserve.</p>
<a id="full">Open full-size sheet</a> <a id="clip">Open reload clip</a> <a href="overview.png">All guns</a></div>
<video muted controls playsinline loop autoplay></video></section>
<a id="sheet"><img alt="Nine weapon inspection frames"></a></main>
<script>
const items=ITEMS, get=id=>document.getElementById(id), select=get('pick');
for(const [id,title] of items)select.add(new Option(title,id));
const change=()=>location.hash=select.value;
function navigate(dir){select.selectedIndex=(select.selectedIndex+dir+items.length)%items.length;change()}
function show(){
let i=items.findIndex(row=>row[0]===location.hash.slice(1));if(i<0)i=0;
select.selectedIndex=i;
const [key,title]=items[i];
document.querySelector('h1').textContent=title;
get('counter').textContent=String(i+1).padStart(2,'0')+' / '+items.length;
document.querySelector('video').src=get('clip').href=key+'.mp4';
document.querySelector('img').src=get('full').href=get('sheet').href=key+'.png';
}
get('prev').onclick=()=>navigate(-1);get('next').onclick=()=>navigate(1);
select.onchange=change;onhashchange=show;onkeydown=e=>{
if(e.target.matches('select,video'))return;
if(e.key==='ArrowLeft')navigate(-1);if(e.key==='ArrowRight')navigate(1)};
show();
</script></html>"""
(folder/'index.html').write_text(page.replace('ITEMS',json.dumps(items).replace('</','<\\/')))

print(folder/'index.html')
