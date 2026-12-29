// Bottle cap art for the vending machines and HUD. Run with Node and gdk-pixbuf-thumbnailer.
import {execFileSync} from "node:child_process"
import {mkdirSync, writeFileSync, mkdtempSync, rmSync} from "node:fs"
import {tmpdir} from "node:os"
import {join} from "node:path"
import {fileURLToPath} from "node:url"

const dest = fileURLToPath(new URL('../assets/ui/perks/',import.meta.url))
const tmp = mkdtempSync(join(tmpdir(),'arrival-caps-'))
mkdirSync(dest,{recursive:true})
const gold='#ffe0a2', white='#fff6d8', dark='#161922'
const path=(d,fill=white)=>`<path fill="${fill}" d="${d}"/>`
const dot=(x,y,r,fill)=>`<circle cx="${x}" cy="${y}" r="${r}" fill="${fill}"/>`
const ring=(r,w,color)=>`<circle cx="64" cy="64" r="${r}" fill="none" stroke="${color}" stroke-width="${w}"/>`
const flip=d=>d+`<g transform="translate(128 0) scale(-1 1)">${d}</g>`
const heart='M64 95 Q52 85 38 70 C14 42 46 23 64 44 C82 23 114 42 90 70 Z'
const star='M64 41 L71 56 88 58 76 70 79 87 64 79 49 87 52 70 40 58 57 56 Z'
const icons={
  mend:['43d8ff','095279',path(heart)+path('M58 48H70V58H80V70H70V80H58V70H48V58H58Z','#096282')],
  twin:['ffae40','993807',flip(path('M38 52Q38 41 48 30Q58 41 58 52V57H38Z M37 62H59V85H37Z M36 89H60V96H36Z'))],
  quicks:['80ef73','116238',
    path('M39 65 A25 25 0 0 1 77 43 L68 52 98 52 96 23 86 34 A37 37 0 0 0 27 65 Z M89 63 A25 25 0 0 1 51 85 L60 76 30 76 32 105 42 94 A37 37 0 0 0 101 63 Z')+
    path('M63 45L51 67H62L58 82L78 59H67L74 45Z',gold)],
  bulwark:['ff6753','8c1426',path('M64 25L97 38V59Q97 86 64 104Q31 86 31 59V38Z')+
    path('M64 37L86 46V60Q86 78 64 91Q42 78 42 60V46Z','#951423')+
    path('M59 46H69V56H79V66H69V77H59V66H49V56H59Z')],
  stams:['d898ff','572292',path('M24 37H70L64 50H37Z M31 55H61L56 65H41Z M41 70H54L51 78Z M77 36L92 44L79 65Q84 73 97 76L100 87Q76 93 55 84Z')+
    path('M55 89Q77 97 99 92L96 98Q74 104 53 95Z',gold)],
  crater:['ffe064','b56409',ring(33,8,white)+path(star)+path('M60 22H68V31H60ZM60 97H68V106H60ZM22 60H31V68H22ZM97 60H106V68H97Z',gold)],
  lucky:['58ebc3','087366',flip(path('M64 60C52 56 26 61 34 44Q35 39 42 38C45 22 63 26 62 44Z M62 65C61 74 59 96 45 93Q39 92 37 84C18 78 25 59 45 63Z'))+
    path('M61 61Q65 89 51 101L62 103Q72 89 67 61Z')+dot(64,62,5,white)],
  wind:['fff889','a68f21',flip(path('M24 36L58 48V61L33 55Z M32 60L53 66V76L40 72Z M43 78L57 82V92Z'))+
    path('M64 93L43 70Q31 50 51 45Q59 45 64 51Q69 45 77 45Q97 50 85 70Z','#735126')+
    path('M64 86L48 67C39 52 55 43 64 60C73 43 89 52 80 67Z')+
    path('M47 29Q64 23 81 29L79 36Q64 32 49 36Z',gold)],
  hoarder:['f6a467','713722',path('M34 46H94L101 58V94H27V58Z M46 41V29H82V41H73V37H55V41Z')+
    path('M27 64H101V70H27ZM40 52H51V94H40ZM77 52H88V94H77Z','#773724')+
    path('M37 60H54V73H37ZM74 60H91V73H74Z',gold)],
  hawkeye:['9ec4ff','273f91',path('M22 64Q64 9 106 64Q64 119 22 64Z')+dot(64,64,20,'#253167')+dot(64,64,9,white)+
    path('M60 25H68V47H60ZM60 81H68V103H60ZM24 60H40V68H24ZM88 60H104V68H88Z',gold)]
}

for (const [id,[light,deep,glyph]] of Object.entries(icons)){
    // Crimped brass, two concentric enamel rings and a raised cream emblem.
    const border=Array.from({length:96},(_,i)=>{
        const a=i*Math.PI/48, r=i%4<2?62:58
        return (64+r*Math.cos(a)).toFixed(2)+','+(64+r*Math.sin(a)).toFixed(2)
    }).join(' ')
    const src=`<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 128 128">
    <defs>
      <linearGradient id="metal" x2="0.35" y2="1">
        <stop stop-color="#fff5c3"/><stop offset=".37" stop-color="#c88a37"/>
        <stop offset=".62" stop-color="#ffecb6"/><stop offset="1" stop-color="#865527"/>
      </linearGradient>
      <radialGradient id="soda" cx=".35" cy=".12" r=".92">
        <stop stop-color="#${light}"/><stop offset="1" stop-color="#${deep}"/>
      </radialGradient>
    </defs>
    <polygon points="${border}" fill="url(#metal)" stroke="${dark}" stroke-width="2.5"/>
    ${dot(64,64,54,dark)}${dot(64,64,51,'url(#soda)')}${ring(46,1.8,white)}
    ${ring(43,2,'#'+deep)}
    <g transform="translate(0 3)" opacity=".55" style="fill:black">${glyph.replaceAll(/fill="[^"]+"/g,'fill="#110f1b"')}</g>
    ${glyph}
    <path d="M25 42Q52 4 94 29Q70 19 25 42Z" opacity=".34" fill="white"/>
    </svg>`
    const input=join(tmp,id+'.svg')
    writeFileSync(input,src)
    execFileSync('gdk-pixbuf-thumbnailer',['-s','256',input,join(dest,id+'.png')])
}
rmSync(tmp,{recursive:true})
