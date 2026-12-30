#!/usr/bin/env python3
"""duba.ino icindeki arayuzden docs/index.html uretir (Firebase'den okuyan surum)."""
s = open("duba/duba.ino", encoding="utf-8").read()
page = s.split('R"rawliteral(')[1].split(')rawliteral"')[0]

def sub(old, new):
    global page
    assert page.count(old) == 1, old
    page = page.replace(old, new)

sub('<script>\nconst $=', '<script src="config.js"></script>\n<script>\nconst $=')
sub('  if(d.epoch<100000) fetch("/api/settime?e="+Math.floor(Date.now()/1000)).catch(()=>{});\n', '')
sub('ok?"Canlı":"Bağlantı koptu"', 'ok?"Canlı":"Duba çevrimdışı"')
sub('''    const r=await fetch("/api/data",{cache:"no-store"});
    render(await r.json()); fail=0; link(true);''', '''    const r=await fetch(FB_URL+"/duba/son.json",{cache:"no-store"});
    const d=await r.json(); if(!d) throw 0;
    const yas=Date.now()/1000-d.epoch;      // cihazin son yazmasindan beri gecen sn
    d.epoch=Math.floor(Date.now()/1000);    // saat tarayicidan
    render(d); fail=0; link(yas<45);''')
sub('<div class="pill">Çalışma ', '<div class="pill"><a href="gecmis.html" style="color:var(--acc);text-decoration:none;font-weight:600">Geçmiş ▸</a></div>\n    <div class="pill">Çalışma ')
open("docs/index.html", "w", encoding="utf-8").write(page)
