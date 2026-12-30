#!/usr/bin/env python3
"""duba.ino icindeki arayuzden docs/index.html uretir (Firebase'den okuyan, grafikli surum)."""
s = open("duba/duba.ino", encoding="utf-8").read()
page = s.split('R"rawliteral(')[1].split(')rawliteral"')[0]

def sub(old, new):
    global page
    assert page.count(old) == 1, old
    page = page.replace(old, new)

GRAFIK = '''
<div class="card gsec" id="grafikler">
  <div class="gtop">
    <div><div class="lbl">Geçmiş Grafikler</div><div class="gdurum" id="gDurum">Yükleniyor…</div></div>
    <div class="gbar">
      <button data-r="gun" class="on">Günlük</button><button data-r="hafta">Haftalık</button><button data-r="ay">Aylık</button>
      <button id="gCsv">CSV indir</button>
    </div>
  </div>
  <div class="ggrid" id="gGrid"></div>
</div>
<style>
.gsec{margin-top:14px}
.gtop{display:flex;justify-content:space-between;align-items:flex-start;gap:12px;flex-wrap:wrap}
.gdurum{font-size:12px;color:var(--mute);margin-top:6px;max-width:560px}
.gbar{display:flex;gap:8px;flex-wrap:wrap}
.gbar button{background:var(--panel);color:var(--text);border:1px solid var(--line);border-radius:999px;padding:6px 14px;font-size:12px;cursor:pointer}
.gbar button.on{border-color:var(--acc);color:var(--acc)}
.ggrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:12px;margin-top:14px}
.gcard{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:14px}
.glbl{font-size:11px;letter-spacing:.14em;text-transform:uppercase;color:var(--mute);font-weight:600;display:flex;justify-content:space-between}
.glbl b{color:var(--text);letter-spacing:0;text-transform:none;font-variant-numeric:tabular-nums}
.gplot{display:flex;gap:6px;margin-top:10px}
.gplot svg{flex:1;height:140px;display:block}
.gy{display:flex;flex-direction:column;justify-content:space-between;font-size:10px;color:var(--mute);font-variant-numeric:tabular-nums;padding:6px 0 4px;min-width:34px;text-align:right}
.gx{display:flex;justify-content:space-between;font-size:10px;color:var(--mute);margin:4px 0 0 40px}
.gsub{font-size:12px;color:var(--mute);margin-top:8px}
.gsub b{color:var(--text)}
</style>
'''

# tum sayfa kaydirilabilir olsun, grafikler altta
sub('  html,body{height:100%;overflow:hidden}', '  html,body{height:auto}')
sub('max-width:none;height:100dvh;display:flex', 'max-width:none;min-height:100dvh;display:flex')
sub('gap:12px;flex:1;min-height:0}\n  .hero', 'gap:12px;flex:none;height:calc(100dvh - 150px);min-height:430px}\n  .hero')
# grafikler: sensor kartlarinin altinda
sub('</div>\n\n</div>\n\n<script>\nconst $=', '</div>\n' + GRAFIK + '\n</div>\n\n<script src="config.js"></script>\n<script src="grafik.js"></script>\n<script>\nconst $=')
sub('  if(d.epoch<100000) fetch("/api/settime?e="+Math.floor(Date.now()/1000)).catch(()=>{});\n', '')
sub('ok?"Canlı":"Bağlantı koptu"', 'ok?"Canlı":"Duba çevrimdışı"')
sub('''    const r=await fetch("/api/data",{cache:"no-store"});
    render(await r.json()); fail=0; link(true);''', '''    const r=await fetch(FB_URL+"/duba/son.json",{cache:"no-store"});
    const d=await r.json(); if(!d) throw 0;
    const yas=Date.now()/1000-d.epoch;      // cihazin son yazmasindan beri gecen sn
    d.epoch=Math.floor(Date.now()/1000);    // saat tarayicidan
    render(d); fail=0; link(yas<45);''')
sub('<div class="pill">Çalışma ', '<div class="pill"><a href="#grafikler" style="color:var(--acc);text-decoration:none;font-weight:600">Grafikler ▾</a></div>\n    <div class="pill">Çalışma ')
sub('<div class="pill"><span class="dot" id="dLink"></span><span id="tLink">Bağlanıyor</span></div>', '<div class="pill"><span class="dot" id="dLink"></span><span id="tLink">Bağlanıyor</span></div>\n    <div class="pill"><a href="#" id="rAc" onclick="return false" style="color:var(--acc);text-decoration:none;font-weight:600">✉ Mail gönder</a></div>')
sub('<script src="grafik.js"></script>', '<script src="grafik.js"></script>\n<script src="rapor.js"></script>')
open("docs/index.html", "w", encoding="utf-8").write(page)
