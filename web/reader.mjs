// SPDX-License-Identifier: Apache-2.0
// Densely coded per-kanji readings, local corrections and accent nuclei.
// The adapter runs on plain JS and the bytes passed to read(); no OS dictionary.
const cache=new WeakMap();
function unpack(b){
  let at=3, x=(b[0]*256+b[1])*256+b[2];
  const hist=n=>Array(n).fill(1), sum=(a,c)=>a+c;
  function get(t){
    const h=t.length,T=h?(t.total||h):t,z=x%16384,q=Math.floor(((z+1)*T-1)/16384);
    let a=q,w=1,i=q;
    if(h){
      a=i=0;
      while(i<h&&a+t[i]<=q)a+=t[i++];
      w=t[i];t[i]+=3;t.total=T+3;
    }
    let k=v=>Math.floor(v*16384/T),lo=k(a);
    x=Math.floor(x/16384)*(k(a+w)-lo)+z-lo;
    while(x<65536)x=x*256+b[at++];
    if(!Number.isFinite(x))throw Error('reader.bin');
    return i;
  }
  const gap=hist(32),count=hist(16),side=hist(4),alt=hist(2),sel=[hist(12),hist(12),hist(12),hist(12)],accent=hist(4);
  const one=[hist(93),hist(93),hist(93)],tail=[hist(98),hist(98),hist(98)];
  const chr=String.fromCharCode,lit=n=>n===91?'ー':n?chr(12448+n):'';
  function spell(k){
    let r=lit(get(one[k]));
    if(!r)return r;
    let s=get(tail[k]);
    if(s===97){while(s=get(tail[1]))r+=lit(s);return r}
    return r+(s<92?lit(s):['ョウ','ュウ','ョク','ャク','ュク'][s-92]);
  }
  function total(t){
    let n=0,a;
    do{a=get(t);n+=a}while(a===t.length-1);
    return n;
  }
  const n=get(4096),keys=[],lex={},kan=hist(n),hir=hist(90),add=hist(4);let cp=19967;
  for(let i=0;i<n;i++)keys.push(chr(cp+=total(gap)+1));
  for(let c of keys){
    let p=spell(0),a=get(accent),solo=get(alt),q=solo?spell(1):p,d=solo?get(accent):a;
    let pool=[[p,a],[q,d]],ctx=[{},{}];
    for(let j=total(count);j;j--){
      let kind=get(side),neighbor=kind>1?keys[get(kan)]:chr(12353+get(hir)),target=get(sel[2*solo+(kind>>1)]);
      const val=target===11?[spell(2),get(add)]:pool[target];
      if(target===11&&pool.length<11)pool.push(val);
      ctx[kind&1][neighbor]=val;
    }
    lex[c]=[pool[0],pool[1],...ctx];
  }
  if(at!==b.length||x!==65536)throw Error('reader.bin');
  cache.set(b,lex);return lex;
}
const seq=s=>s.split(' ');
const D=seq('ゼロ イチ ニ サン ヨン ゴ ロク ナナ ハチ キュー');
const days=seq(' ツイタチ フツカ ミッカ ヨッカ イツカ ムイカ ナノカ ヨーカ ココノカ トーカ');
function number(s){
  if(s[0]==='0'||s.length>16)return [...s].map(c=>D[c]).join('');
  const unit=['','ジュー','ヒャク','セン'],group=['','マン','オク','チョー'];
  let r='',u='';
  for(let i=0;i<s.length;i++){
    const c=+s[s.length-i-1],k=i%4;
    if(c)u=((k===2&&({3:'サンビャク',6:'ロッピャク',8:'ハッピャク'})[c])||
      (k===3&&({3:'サンゼン',8:'ハッセン'})[c])||
      ((k&&c===1?'':D[c])+unit[k]))+u;
    if(k===3||i===s.length-1){if(u)r=u+group[i>>2]+r;u=''}
  }
  return r;
}
function counted(s,c,next){
  const n=+s,k=n%10,t=number(s);
  if(c==='日'){
    if(n===1&&!next.startsWith('付'))return 'イチニチ';
    if(days[n])return days[n];
    if(n===20)return 'ハツカ';
    if(n===14||n===24)return (n===24?'ニ':'')+'ジューヨッカ';
  }
  if(c==='月'&&n<=12)return (({4:'シ',7:'シチ',9:'ク'})[n]||t)+'ガツ';
  if(c==='時'||c==='日')return t.replace(/ヨン$/,'ヨ').replace(/ナナ$/,'シチ').replace(/キュー$/,'ク')+(c==='時'?'ジ':'ニチ');
  if(c==='年')return t.replace(/ヨン$/,'ヨ')+'ネン';
  if(c==='人')return n===1?'ヒトリ':n===2?'フタリ':t.replace(/ヨン$/,'ヨ')+'ニン';
  if(c==='つ')return seq(' ヒトツ フタツ ミッツ ヨッツ イツツ ムッツ ナナツ ヤッツ ココノツ トオ')[n]||t+'ツ';
  if(c==='分'&&/^の[\d一二三四五六七八九十]/.test(next))return t+'ブン';
  const end=({本:'ホン',匹:'ヒキ',分:'フン',個:'コ',回:'カイ',階:'カイ',歳:'サイ',冊:'サツ',点:'テン',秒:'ビョー',円:'エン',枚:'マイ',番:'バン',行:'ギョー',列:'レツ',限:'ゲン',台:'ダイ',倍:'バイ',度:'ド',杯:'ハイ'})[c];
  if(!end)return t;
  if(c==='歳'&&n===20)return 'ハタチ';
  if(c==='階'&&k===3)return t+'ガイ';
  if(!'本匹杯分個回階歳冊点'.includes(c))return t+end;
  let p=t.replace(/(イチ|ハチ|ジュー|ヒャク)$/,(m)=>m.slice(0,-1)+'ッ');
  if(!'歳冊点'.includes(c))p=p.replace(/ロク$/,'ロッ');
  if(!'本匹杯分'.includes(c))return p+end;
  if(c==='分'&&k===4)return t+'プン';
  const shift=p.endsWith('ッ')?2:/サン$|セン$|マン$/.test(p)?(c==='分'?2:1):0;
  return p+String.fromCharCode(end.charCodeAt(0)+shift)+end.slice(1);
}
function prepare(text){
  const letters=seq('エー ビー シー ディー イー エフ ジー エイチ アイ ジェー ケー エル エム エヌ オー ピー キュー アール エス ティー ユー ブイ ダブリュー エックス ワイ ゼット');
  return text.replace(/⁻?[⁰¹²³⁴⁵⁶⁷⁸⁹]+/g,s=>'ノ'+s.normalize('NFKC')+'ジョー')
  .replace(/\^\{?(-?\d+)\}?/g,'ノ$1ジョー')
  .normalize('NFKC').replace(/(?<=\d)\s*([/⁄])\s*(?=\d)/g,'$1').replace(/髙/g,'高').replace(/﨑/g,'崎').replace(/𠮷/g,'吉').replace(/明後日/g,'アサッテ').replace(/一昨日/g,'オトトイ').replace(/時々/g,'トキドキ').replace(/日々/g,'ヒビ').replace(/(?<=\d),(?=\d{3}(?!\d))/g,'')
  .replace(/(\d{4})[-/.](\d\d?)[-/.](\d\d?)/g,(_,a,b,c)=>a+'年'+(+b)+'月'+(+c)+'日')
  .replace(/(\d+)[/⁄](\d+)/g,(m,a,b,i,s)=>!/^に(?:[分減増割変直相等近比]|する|し[また]|な[るりっ])/.test(s.slice(i+m.length))&&m.includes('/')&&+a>0&&+a<=12&&+b>0&&+b<=31&&(/^(?:に|から|まで|の[予午朝夜]|[（(]|開催|発売|締切)/.test(s.slice(i+m.length))||+b>12&&!/^[をはで×÷=]/.test(s.slice(i+m.length)))?(+a)+'月'+(+b)+'日':b+'分の'+a)
  .replace(/(\d\d?):(\d\d)(?::(\d\d))?/g,(_,a,b,c)=>(+a)+'時'+(+b?(+b)+'分':'')+(c?(+c)+'秒':''))
  .replace(/[〇一二三四五六七八九十百千]+/g,(v,i,s)=>{
    const after=s.slice(i+v.length);
    if(v==='十'&&/^分(?!間|後|前|の[一二三四五六七八九十\d])/.test(after))return 'ジュー';
    if(!/^(?:[ヶかカケ]月|[月日時人年つ本匹個回階歳冊点秒円枚番台倍度杯行列限分万億])/.test(after)&&!s.slice(0,i).endsWith('分の')&&/^[一-鿿ぁ-ゖ]/.test(after)||i&&K(s[i-1])&&!/[第毎約全月年]/.test(s[i-1])&&!/^分の/.test(after))return v;
    let d='',n=0;
    for(let c of v){
      const digit='〇一二三四五六七八九'.indexOf(c);
      if(digit>=0)d+=digit;
      else{n+=(+d||1)*({十:10,百:100,千:1000})[c];d=''}
    }
    return n?n+Number(d):d;
   })
  .replace(/(\d+)[ヶかカケ]月(後|間)?/g,(_,n,d)=>counted(n,'個','').slice(0,-1)+'カゲツ'+(d?d==='後'?'ゴ':'カン':''))
  .replace(/(\d+)月0?(\d+)日/g,(_,m,d)=>'/'+counted(String(+m),'月','')+'/'+(+d===1?'ツイタチ':counted(String(+d),'日','')))
  .replace(/(\d+(?:\.\d+)?)\s*km\/h\b/gi,'ジソク$1キロメートル')
  .replace(/(\d+(?:\.\d+)?)\s*m\/s\b/gi,'ビョーソク$1メートル')
  .replace(/(?<=\d)\s*(mm|cm|kg|ml|km|[mgLl]|°C|[kM]?Hz)\b/gi,x=>({kg:'キログラム',cm:'センチメートル',km:'キロメートル',mm:'ミリメートル',ml:'ミリリットル',g:'グラム',m:'メートル',l:'リットル','°c':'ド',hz:'ヘルツ',khz:'キロヘルツ',mhz:'メガヘルツ'})[x.trim().toLowerCase()]||x)
  .replace(/(\d+)\.(\d+)/g,(_,a,b)=>number(a)+'テン'+[...b].map(c=>D[c]).join(''))
  .replace(/(\d+)([月日時分人年つ本匹個回階歳冊点秒円枚番台倍度杯行列限]?)(後|間|生|末|半)?/g,(m,a,c,d,i,s)=>counted(a,c,s.slice(i+m.length))+(d?(/[年日時分秒月]/.test(c)?({後:'ゴ',間:'カン',生:'セー',末:'マツ',半:'ハン'})[d]:d):'')+(/[年月日]/.test(c)&&/\d/.test(s[i+m.length])?'/':''))
  .replace(/[πΠθΣ√±%=+×÷−-]/g,c=>({π:'パイ',Π:'パイ',θ:'シータ',Σ:'シグマ','√':'ルート','±':'プラスマイナス','%':'パーセント','=':'イコール','+':'プラス','×':'カケル','÷':'ワル'})[c]||'マイナス')
  .replace(/[a-z]+/gi,s=>({python:'パイソン',html:'エイチティーエムエル',web:'ウェブ',data:'データ'})[s.toLowerCase()]||[...s.toUpperCase()].map(c=>letters[c.charCodeAt(0)-65]).join(''))
  .replace(/([一-鿿])々/g,'$1$1').replace(/[ヶゖ]/g,'ケ').replace(/[ヵゕ]/g,'カ').replace(/〇/g,'ゼロ');
}
const K=c=>c>='一'&&c<='鿿',T=c=>c>='ァ'&&c<='ヺ'||c==='ー',H=c=>c>='ぁ'&&c<='ゖ';
function long(s){
 return s.replace(/([オコゴソゾトドノホボポモヨロョォ])ウ/g,'$1ー').replace(/([エケゲセゼテデネヘベペメレェ])イ/g,'$1ー');
}
export function read(text,bytes,unknown){
 const dict=cache.get(bytes)||unpack(bytes),s=[...prepare(text)];
 let out='',part='',drop=0,sep='',mark='';
 function flush(){
   if(!part)return;
   out+=(out?sep:'')+(drop?part.slice(0,drop)+"'"+part.slice(drop):part);
   sep='/';part='';drop=0;
 }
 for(let i=0;i<s.length;i++){
   let c=s[i],x=s[i-1],y=s[i+1],v=dict[c],r='',a=0;
   if(v){
     const single=!(K(x)||K(y));
     [r,a]=v[2][y]??v[3][x]??v[+single];
     r=long(r);
   }else if(H(c)){
     r=String.fromCharCode(c.charCodeAt(0)+96);
     if(c==='は'&&(K(x)||T(x)||H(x)&&!(x==='お'&&y==='よ')&&y!=='ず'&&y!=='じ'))r='ワ';
     if(c==='へ'&&(K(x)||T(x)||'のとに'.includes(x)))r='エ';
     if(c==='を')r='オ';
     if(/ます|まし|せん|しい|れる|ある|なる|なっ|てる|です|さい|なが|もう|いつ|どこ|なん|きる|ない|ちょ|ねえ|まだ|これ|それ|どう|まで|たら/.test(c+y))a=1;
   }else if(T(c))r=c;
   else{
     if(/[\p{L}\p{N}]/u.test(c))unknown?.(c);
     if(c==='/')flush();else if(/[。、!?，,.…、;:~\n]/.test(c)){flush();sep='_';if(/[!?]/.test(c))mark=c==='?'?'？':'！'}
     continue;
   }
   if(!r){unknown?.(c);continue;}
   mark='';
   if((K(c)||T(c))&&(H(x)&&!/[おご]/.test(x)||K(c)!==K(x)&&!H(x)||K(c)&&part.length>8))flush();
   if(r==='ー'&&!part)continue;
   if(a&&!drop){
     let j=Math.min(a,r.length);if(r[j]&&'ャュョァィゥェォ'.includes(r[j]))j++;
     drop=part.length+j;
   }
   part+=r;
 }
 flush();return out.replace(/(キョ|ショ|ヨ|ド|ソ|ト)('?)ウ/g,'$1$2ー')+(out?mark:'');
}
