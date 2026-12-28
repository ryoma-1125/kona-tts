# SPDX-License-Identifier: Apache-2.0
from pathlib import Path
import json,os,subprocess as sp
from zopfli.zlib import compress
p=Path(__file__).resolve().parents[1]/'demos'
output=p.parent/'dist'
build=p.parent/'build'
build.mkdir(exist_ok=True)
output.mkdir(exist_ok=True)
def encode(raw):
 data=bytearray(raw)
 acc=k=0;out=[]
 for i in range(len(data)+1):
  acc|=(data[i] if i<len(data) else 0)<<k;k+=8
  while k>=13 or i==len(data) and k>8:
   r=acc&127;acc>>=7;k-=7
   if r<96: out.append(chr(32+r+(r>=28)) if r<94 else chr(r-85))
   else:
    n=6 if r<123 else 5
    out.append(chr(160+((r-96)*64 if n==6 else 1728+(r-123)*32)+(acc&((1<<n)-1))))
    k-=n;acc>>=n
 return ''.join(out)
# Only shorten private AVR8js field names. Browser APIs and the worker protocol are kept.
internal = 'dataView cycles cpu config writeHooks readData writeData progMem setInterruptFlag ocrUpdateMode updateCompPin compA compB compC tcnt progBytes ocrA ocrB ocrC nextOcrA nextOcrB nextOcrC highByteTemp UCSRB UCSRA UCSRC nextInterrupt addClockEvent externalClockPort clearInterrupt countingUp lastCycle tcntNext tcntUpdated TIFR TIMSK OCFA OCFB updateInterruptEnable onConfigurationChange rxBusyValue readHooks nextClockEvent gpioByPort updateDivider TCCRA TCCRB topValue timerMode rxByte lineBuffer pendingInterrupts hasOCRC icr divider OCFC clearInterruptByFlag onByteTransmit onRxComplete'.split()
internal += '''pc22Bits clockEventPool maxInterrupt tovUpdateMode externalClockRisingEdge
 updateWGMConfig timerOverridePin onLineTransmit cyclesPerChar sramBytes onWatchdogReset
 queueInterrupt clearClockEvent timerUpdated externalClockListeners externalClockCallback
 checkForceCompare updateCompA updateCompB updateCompC freqHz bitsPerChar writeByte
 multiplier data16 gpioPorts inverseFlag interruptsEnabled ovfInterrupt compAInterrupt
 compBInterrupt compCInterrupt TCNT OCRB TCCRC UBRRH UBRRL OCRA UBRR OCRC'''.split()
for stem in ['page','worker']:
 flags=['--mangle-props=^('+'|'.join(internal)+')$'] if stem=='worker' else []
 sp.run([os.environ.get('ESBUILD','esbuild'),str(p/(stem+'.mjs')),*flags,'--bundle','--minify','--charset=utf8','--target=es2022','--format='+('esm' if stem=='page' else 'iife'),'--outfile='+str(build/(stem+'.js')),'--log-level=error'],check=True)
files=[build/'page.js',build/'worker.js',p/'ui.html',p/'credits.txt',p.parent/'licenses/avr8js-MIT.txt',p.parent/'licenses/avr-libc.txt',p.parent/'LICENSE']
for ident in ['168','328p']:
 name='ATmega'+ident.upper()
 prefix=build/'avr'/('atmega'+ident)
 info=json.loads(prefix.with_suffix('.json').read_text())
 items=[f.read_bytes() for f in files]+[prefix.with_suffix('.bin').read_bytes()]
 assert len(items[-1])==info['rom']
 lens=[0]
 for b in items:lens.append(lens[-1]+len(b))
 payload=compress(b''.join(items),numiterations=40)[2:-4]
 packed=encode(payload)
 cfg=json.dumps({'small':ident=='168','ram':info['ram']},separators=(',',':'))
 boot="""<!doctype html><html lang=ja><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>kona-tts · @NAME@</title><body><div id=a>準備中…</div><script id=p type=x>@DATA@</script><script>
(async()=>{let d=[],w=0,k=0;
for(let c of p.textContent){let x=c.charCodeAt(0),n=x<160?7:x<1888?13:12,z=x<32?x+85:x<160?x-32-(x>60):n==13?96+((x-160)>>6)+((x-160&63)<<7):123+((x-1888)>>5)+((x-1888&31)<<7);w|=z<<k;k+=n;while(k>=8){d.push(w&255);w>>=8;k-=8}}
let b=new Uint8Array(await new Response(new Blob([new Uint8Array(d.slice(0,@LEN@))]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer()),h=(i,j)=>new TextDecoder().decode(b.subarray(i,j));
a.innerHTML=h(@2@,@3@);
(await import(URL.createObjectURL(new Blob([b.subarray(0,@1@)],{type:'text/javascript'})))).default(b.subarray(@1@,@2@),b.slice(@7@),@CFG@,h(@3@,@7@))
})().catch(e=>{a.textContent='新しいChromeかSafariで開いてください。';console.error(e)})</script></body></html>"""
 for i,n in enumerate(lens):boot=boot.replace('@'+str(i)+'@',str(n))
 n=len(payload)
 out=boot.replace('@CFG@',cfg).replace('@LEN@',str(n)).replace('@NAME@',name).replace('@DATA@',packed)
 dest=output/('kona-tts-'+name.lower()+'.html');dest.write_bytes(out.encode())
 print(name,len(items[-1]),n,dest.stat().st_size)

 assert dest.stat().st_size<=50000
