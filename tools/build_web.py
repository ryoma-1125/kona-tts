# SPDX-License-Identifier: Apache-2.0
"""Build one standalone, offline HTML. The budget includes everything written on disk."""
import sys,json,os,subprocess as sp,hashlib,zlib,re
from pathlib import Path
p=Path(__file__).resolve().parents[1]/'web'
out=p.parent/'build'
def compress(data,iterations=0):
 if iterations:
  from zopfli.zlib import compress as z
  return z(data,numiterations=iterations)[2:-4]
 return zlib.compress(data,9)[2:-4]
def encode(data):
 # 13 bits per pair of printable ASCII chars; the '<' character is excluded.
 chars=''.join(chr(i) for i in range(33,127) if i!=60)
 buf=[];acc=n=0
 for v in data:
  acc|=v<<n;n+=8
  if n>=13:
   d=acc&8191;buf.extend((chars[d%91],chars[d//91]));n-=13;acc>>=13
 if n:buf.extend((chars[acc%91],chars[acc//91]))
 return ''.join(buf)
def package(tag='release',b=12):
 sub=out/tag;sub.mkdir(parents=True,exist_ok=True)
 vb=(p/'voice.bin').read_bytes()
 db=(p/'reader.bin').read_bytes()
 sp.run([os.environ.get('ESBUILD','esbuild'),p/'app.mjs','--minify','--target=es2022','--charset=utf8','--format=esm','--bundle','--log-level=error','--outfile='+str(sub/'app.js')],check=True)
 js=(sub/'app.js').read_bytes()
 ui=(p/'ui.html').read_text()
 ui=re.sub(r'>\s+<','><',ui).replace('\n','').encode()
 license=((p/'notice.txt').read_text()+'\n'+(p.parent/'LICENSE').read_text()).encode()
 sections=[js,ui,vb,db,license]
 # Encode each separately. Keep JS/CSS and the full license off the model's entropy tables.
 payloads=[compress(js+ui+license,b),compress(vb,b),db]
 boot="""<!doctype html><html lang=ja><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>kona-tts • 日本語読み上げ</title><body><div id=a>準備中…</div><script type=x id=p>@DATA@</script><script>
(async()=>{
let t=document.querySelector('#p').textContent,d=new Uint8Array(@N@),w=0,k=0,i=0,j=0,g=()=>{let x=t.charCodeAt(i++);return x-33-(x>60)};
while(j<d.length){if(k<8){w|=(g()+91*g())<<k;k+=13}d[j++]=w&255;w>>=8;k-=8}
let u=async(a,b)=>new Uint8Array(await new Response(new Blob([d.slice(a,b)]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer()),s=await u(0,@I@),h=(i,j)=>new TextDecoder().decode(s.subarray(i,j));
a.innerHTML=h(@J@,@UI@);
let m=await import(URL.createObjectURL(new Blob([s.subarray(0,@J@)],{type:'text/javascript'})));
m.default(await u(@I@,@V@),d.subarray(@V@),h(@UI@),@SIZE@)
})().catch(e=>{a.textContent="読み込めませんでした。新しい Chrome か Safari で開いてください。";console.error(e)})
</script></body></html>"""
 binary=b''.join(payloads)
 for key,v in dict(N=len(binary),I=len(payloads[0]),J=len(js),UI=len(js)+len(ui),V=sum(map(len,payloads[:2]))).items():boot=boot.replace('@'+key+'@',str(v))
 boot=boot.replace('@SIZE@','00000')
 encoded=encode(binary)
 raw=boot.replace('@DATA@',encoded)
 size=len(raw.encode())
 raw=raw.replace(',00000)\n})()',','+str(size)+')\n})()')
 assert len(raw.encode())==size and ',00000)\n})()' not in raw
 dest=p.parent/'dist'/'kona-tts.html'
 dest.parent.mkdir(exist_ok=True)
 dest.write_bytes(raw.encode())
 meta=dict(name=tag,unpacked=dict(zip(('js','ui','voice','reader','notices'),map(len,sections))),packed=dict(app=len(payloads[0]),voice=len(payloads[1]),dictionary=len(db)),encoded=len(encoded),boot=size-len(encoded),total=size,sha256=hashlib.sha256(raw.encode()).hexdigest())
 (sub/'info.json').write_text(json.dumps(meta,indent=2))
 print(meta)
 return size
if __name__=='__main__':
 size=package(os.getenv('TAG','release'),int(os.getenv('Z','12')))
 if size>50000: print('Above budget:',size-50000);sys.exit(1)
