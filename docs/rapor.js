// NETA Duba · veri raporu (PDF için yazdır/kaydet) + e-posta taslağı
(function () {
  var S = [
    { k: "t",  ad: "Hava sıcaklığı",       br: "°C",  renk: "#dc2626" },
    { k: "sw", ad: "Su sıcaklığı",         br: "°C",  renk: "#0891b2" },
    { k: "h",  ad: "Bağıl nem",            br: "%",   renk: "#2563eb" },
    { k: "p",  ad: "Hava basıncı",         br: "hPa", renk: "#7c3aed" },
    { k: "tb", ad: "Su berraklığı",        br: "%",   renk: "#059669" },
    { k: "w",  ad: "Titreşim indeksi",     br: "",    renk: "#d97706" },
    { k: "d",  ad: "Su seviyesi (mesafe)", br: "cm",  renk: "#0d9488" }
  ];
  var $ = function (id) { return document.getElementById(id); };
  var pad = function (n) { return String(n).padStart(2, "0"); };
  var tarih = function (e) { var d = new Date(e * 1000); return pad(d.getDate()) + "." + pad(d.getMonth() + 1) + "." + d.getFullYear() + " " + pad(d.getHours()) + ":" + pad(d.getMinutes()); };
  var gunStr = function (e) { var d = new Date(e * 1000); return d.getFullYear() + "-" + pad(d.getMonth() + 1) + "-" + pad(d.getDate()); };
  var esc = function (s) { return String(s).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); };

  // --- arayüz ---
  var css = document.createElement("style");
  css.textContent =
    ".rmodal{position:fixed;inset:0;background:rgba(2,6,15,.72);display:none;align-items:center;justify-content:center;z-index:9999;padding:14px}" +
    ".rmodal.on{display:flex}" +
    ".rbox{background:#121a2e;border:1px solid #243452;border-radius:18px;max-width:460px;width:100%;max-height:92vh;overflow:auto;padding:20px;color:#e8eefc;font-size:14px;box-shadow:0 20px 60px rgba(0,0,0,.5)}" +
    ".rbox h3{margin:0 0 4px;font-size:17px}.rbox .rs{color:#8aa0c8;font-size:12px;margin-bottom:14px}" +
    ".rbox label.rl{display:block;font-size:11px;letter-spacing:.12em;text-transform:uppercase;color:#8aa0c8;margin:14px 0 6px;font-weight:600}" +
    ".rchk{display:grid;grid-template-columns:1fr 1fr;gap:6px}" +
    ".rchk label{display:flex;gap:7px;align-items:center;background:#0e1527;border:1px solid #243452;border-radius:10px;padding:7px 9px;font-size:13px;cursor:pointer}" +
    ".rseg{display:flex;gap:6px;flex-wrap:wrap}" +
    ".rseg button{background:#0e1527;color:#e8eefc;border:1px solid #243452;border-radius:999px;padding:6px 13px;font-size:12px;cursor:pointer}" +
    ".rseg button.on{border-color:#38bdf8;color:#38bdf8}" +
    ".rbox input[type=date],.rbox input[type=email]{width:100%;box-sizing:border-box;background:#0e1527;color:#e8eefc;border:1px solid #243452;border-radius:10px;padding:8px 10px;font-size:14px}" +
    ".rdates{display:none;grid-template-columns:1fr 1fr;gap:8px;margin-top:8px}.rdates.on{display:grid}" +
    ".ract{display:flex;gap:8px;margin-top:18px;flex-wrap:wrap}" +
    ".ract button{flex:1;min-width:120px;border-radius:12px;padding:10px 12px;font-size:14px;font-weight:600;cursor:pointer;border:1px solid #243452;background:#0e1527;color:#e8eefc}" +
    ".ract button.pri{background:#0ea5e9;border-color:#0ea5e9;color:#04121f}" +
    ".rmsg{font-size:12px;color:#fbbf24;margin-top:10px;min-height:16px}" +
    ".rnot{font-size:11px;color:#8aa0c8;margin-top:12px;line-height:1.5}";
  document.head.appendChild(css);

  var m = document.createElement("div");
  m.className = "rmodal"; m.id = "rModal";
  m.innerHTML =
    '<div class="rbox" role="dialog" aria-label="Veri al">' +
    '<h3>Veri raporu al</h3><div class="rs">Seçtiğin veriler ve zaman aralığı için PDF rapor hazırlanır; araştırmanda kullanabilirsin.</div>' +
    '<label class="rl">Hangi veriler?</label><div class="rchk" id="rChk"></div>' +
    '<label class="rl">Zaman aralığı</label>' +
    '<div class="rseg" id="rSeg"><button data-a="1">Son 24 saat</button><button data-a="7" class="on">Son 7 gün</button><button data-a="30">Son 30 gün</button><button data-a="x">Tarih seç</button></div>' +
    '<div class="rdates" id="rDates"><input type="date" id="rD1"><input type="date" id="rD2"></div>' +
    '<label class="rl">E-posta (isteğe bağlı)</label><input type="email" id="rMail" placeholder="ornek@mail.com">' +
    '<div class="ract"><button class="pri" id="rPdf">PDF raporu oluştur</button><button id="rMailBtn">E-posta taslağı</button><button id="rCsv">CSV</button></div>' +
    '<div class="rmsg" id="rMsg"></div>' +
    '<div class="rnot">PDF: açılan raporda yazdır penceresinde “PDF olarak kaydet”i seç. E-posta taslağı, özet bilgiyi mail uygulamanda açar; PDF dosyasını sen eklersin.</div>' +
    '<div class="ract"><button id="rKapat">Kapat</button></div></div>';
  document.body.appendChild(m);

  var chk = $("rChk");
  S.forEach(function (s) {
    var l = document.createElement("label");
    l.innerHTML = '<input type="checkbox" value="' + s.k + '" checked> ' + s.ad;
    chk.appendChild(l);
  });
  var aralik = "7";
  var bugun = new Date(); $("rD2").value = gunStr(bugun.getTime() / 1000);
  $("rD1").value = gunStr(bugun.getTime() / 1000 - 7 * 86400);
  $("rSeg").querySelectorAll("button").forEach(function (b) {
    b.onclick = function () {
      $("rSeg").querySelectorAll("button").forEach(function (x) { x.classList.remove("on"); });
      b.classList.add("on"); aralik = b.dataset.a;
      $("rDates").classList.toggle("on", aralik === "x");
    };
  });
  var ac = function () { $("rMsg").textContent = ""; m.classList.add("on"); };
  var kapat = function () { m.classList.remove("on"); };
  $("rKapat").onclick = kapat;
  m.addEventListener("click", function (e) { if (e.target === m) kapat(); });
  var btn = document.getElementById("rAc"); if (btn) btn.onclick = ac;

  function secili() { return Array.prototype.map.call(chk.querySelectorAll("input:checked"), function (i) { return i.value; }); }
  function sinir() {
    var now = Math.floor(Date.now() / 1000);
    if (aralik === "x") {
      var a = Math.floor(new Date($("rD1").value + "T00:00:00").getTime() / 1000);
      var b = Math.floor(new Date($("rD2").value + "T23:59:59").getTime() / 1000);
      return (a && b && b > a) ? [a, Math.min(b, now)] : null;
    }
    return [now - Number(aralik) * 86400, now];
  }

  async function getir(a, b) {
    var gun = (b - a) / 86400;
    var yol = gun <= 2.01 ? "olcumler" : "saatlik";
    var url = FB_URL + "/duba/" + yol + ".json?orderBy=%22$key%22&startAt=%22" + a + "%22&endAt=%22" + b + "%22";
    var r = await fetch(url, { cache: "no-store" });
    var o = await r.json();
    var v = o ? Object.values(o).filter(function (x) { return x && x.epoch; }).sort(function (x, y) { return x.epoch - y.epoch; }) : [];
    return { yol: yol, veri: v };
  }
  async function hazirla() {
    var keys = secili(), sn = sinir(), msg = $("rMsg");
    if (!keys.length) { msg.textContent = "En az bir veri seç."; return null; }
    if (!sn) { msg.textContent = "Tarih aralığını kontrol et."; return null; }
    msg.textContent = "Veri alınıyor…";
    var g; try { g = await getir(sn[0], sn[1]); } catch (e) { msg.textContent = "Veri alınamadı. İnternetini kontrol et."; return null; }
    if (!g.veri.length) { msg.textContent = "Bu aralıkta kayıt yok. (Saatlik özetler yeni başladı; 7/30 gün için biraz bekle.)"; return null; }
    msg.textContent = g.veri.length + " kayıt bulundu.";
    return { keys: keys, sn: sn, yol: g.yol, veri: g.veri };
  }
  function ozet(d) {
    return d.keys.map(function (k) {
      var s = S.filter(function (x) { return x.k === k; })[0];
      var v = d.veri.filter(function (x) { return x[k] != null; }).map(function (x) { return x[k]; });
      if (!v.length) return { s: s, n: 0 };
      var top = 0, mn = 1e9, mx = -1e9;
      v.forEach(function (y) { top += y; if (y < mn) mn = y; if (y > mx) mx = y; });
      if (d.yol === "saatlik") {
        d.veri.forEach(function (x) { if (x[k + "_min"] != null) { mn = Math.min(mn, x[k + "_min"]); mx = Math.max(mx, x[k + "_max"]); } });
      }
      return { s: s, n: v.length, mn: mn, mx: mx, ort: top / v.length };
    });
  }
  function svgGrafik(d, s) {
    var n = d.veri.filter(function (x) { return x[s.k] != null; });
    if (n.length < 2) return "<p class='yok'>Yeterli veri yok.</p>";
    var vals = n.map(function (x) { return x[s.k]; });
    var mn = Math.min.apply(null, vals), mx = Math.max.apply(null, vals), r = (mx - mn) || 1;
    var t0 = n[0].epoch, t1 = n[n.length - 1].epoch, dt = (t1 - t0) || 1;
    var kop = d.yol === "saatlik" ? 10800 : 600, W = 640, H = 150, PL = 44, seg = [[]];
    n.forEach(function (x, i) { if (i && x.epoch - n[i - 1].epoch > kop) seg.push([]); seg[seg.length - 1].push(x); });
    var X = function (e) { return (PL + (e - t0) / dt * (W - PL - 8)).toFixed(1); };
    var Y = function (v) { return (H - 18 - (v - mn) / r * (H - 34)).toFixed(1); };
    var o = '<svg viewBox="0 0 ' + W + " " + H + '" xmlns="http://www.w3.org/2000/svg">' +
      '<line x1="' + PL + '" y1="16" x2="' + W + '" y2="16" stroke="#ddd"/><line x1="' + PL + '" y1="' + (H - 18) + '" x2="' + W + '" y2="' + (H - 18) + '" stroke="#ddd"/>' +
      '<text x="' + (PL - 4) + '" y="20" font-size="10" text-anchor="end" fill="#555">' + mx.toFixed(1) + '</text>' +
      '<text x="' + (PL - 4) + '" y="' + (H - 15) + '" font-size="10" text-anchor="end" fill="#555">' + mn.toFixed(1) + '</text>' +
      '<text x="' + PL + '" y="' + (H - 3) + '" font-size="10" fill="#555">' + tarih(t0) + '</text>' +
      '<text x="' + W + '" y="' + (H - 3) + '" font-size="10" text-anchor="end" fill="#555">' + tarih(t1) + '</text>';
    seg.forEach(function (sg) {
      if (sg.length === 1) { o += '<circle cx="' + X(sg[0].epoch) + '" cy="' + Y(sg[0][s.k]) + '" r="1.8" fill="' + s.renk + '"/>'; return; }
      o += '<polyline fill="none" stroke="' + s.renk + '" stroke-width="1.3" points="' + sg.map(function (x) { return X(x.epoch) + "," + Y(x[s.k]); }).join(" ") + '"/>';
    });
    return o + "</svg>";
  }

  function raporHtml(d) {
    var oz = ozet(d), son = d.veri[d.veri.length - 1];
    var konum = (son.gps && son.lat) ? son.lat.toFixed(5) + "° K, " + son.lon.toFixed(5) + "° D (GPS)" : "GPS sabitlenmemiş; varsayılan konum: Alanya açıkları (yaklaşık)";
    var tablo = '<table><tr><th>Ölçüm</th><th>Kayıt</th><th>En düşük</th><th>Ortalama</th><th>En yüksek</th><th>Birim</th></tr>';
    oz.forEach(function (x) {
      tablo += x.n ? "<tr><td>" + x.s.ad + "</td><td>" + x.n + "</td><td>" + x.mn.toFixed(2) + "</td><td>" + x.ort.toFixed(2) + "</td><td>" + x.mx.toFixed(2) + "</td><td>" + x.s.br + "</td></tr>"
                   : "<tr><td>" + x.s.ad + "</td><td colspan='5'>Bu aralıkta veri yok</td></tr>";
    });
    tablo += "</table>";
    var gr = d.keys.map(function (k) {
      var s = S.filter(function (x) { return x.k === k; })[0];
      return '<div class="g"><h3>' + s.ad + (s.br ? " (" + s.br + ")" : "") + "</h3>" + svgGrafik(d, s) + "</div>";
    }).join("");
    var url = location.origin + location.pathname;
    return '<!DOCTYPE html><html lang="tr"><head><meta charset="UTF-8"><title>NETA Duba Veri Raporu</title><style>' +
      "@page{size:A4;margin:14mm}body{font-family:Helvetica,Arial,sans-serif;color:#111;font-size:12px;line-height:1.45;margin:0;padding:16px}" +
      "h1{font-size:20px;margin:0 0 2px}h2{font-size:14px;margin:18px 0 6px;border-bottom:1px solid #ccc;padding-bottom:3px}h3{font-size:12px;margin:0 0 2px}" +
      ".m{color:#555}table{border-collapse:collapse;width:100%}th,td{border:1px solid #ccc;padding:4px 6px;text-align:left}th{background:#f1f5f9}" +
      ".g{margin:8px 0;page-break-inside:avoid}svg{width:100%;height:auto}.yok{color:#888}.u{background:#fff8e1;border:1px solid #f5d77a;padding:8px 10px;border-radius:6px;margin-top:14px}" +
      ".pb{position:fixed;top:8px;right:8px}@media print{.pb{display:none}}</style></head><body>" +
      '<button class="pb" onclick="window.print()">Yazdır / PDF kaydet</button>' +
      "<h1>NETA Duba · Veri Raporu</h1><div class='m'>Otonom deniz üstü gözlem istasyonu (bioglowduba)</div>" +
      "<h2>Rapor bilgileri</h2><div>Dönem: <b>" + tarih(d.sn[0]) + " – " + tarih(d.sn[1]) + "</b><br>Veri türü: " +
      (d.yol === "saatlik" ? "saatlik ortalamalar (min–maks bandı ile)" : "dakikalık ölçümler") + "<br>Konum: " + konum +
      "<br>Rapor oluşturma: " + tarih(Date.now() / 1000) + "<br>Kaynak: " + esc(url) + "</div>" +
      "<h2>Özet</h2>" + tablo + "<h2>Grafikler</h2>" + gr +
      '<div class="u"><b>Kullanım notu:</b> Veriler düşük maliyetli sensörlerle (DHT21, BMP180, DS18B20, AJ-SR04M, bulanıklık sensörü) toplanmıştır. Sensörler laboratuvarda kalibre edilmemiştir; mutlak ölçüm yerine eğilim ve karşılaştırma için uygundur. Titreşim indeksi cm cinsinden dalga yüksekliği değildir. Kesintisiz kayıt garantisi yoktur; boşluklar cihazın çevrimdışı olduğu zamanlardır. Yayında kaynak olarak “NETA Duba, ' + new Date().getFullYear() + '” belirtiniz.</div>' +
      "<script>setTimeout(function(){window.print()},700)<\/script></body></html>";
  }

  $("rPdf").onclick = async function () {
    var d = await hazirla(); if (!d) return;
    var w = window.open("", "_blank");
    if (!w) { $("rMsg").textContent = "Açılır pencere engellendi; bu site için izin ver."; return; }
    w.document.open(); w.document.write(raporHtml(d)); w.document.close();
  };
  $("rCsv").onclick = async function () {
    var d = await hazirla(); if (!d) return;
    var kol = ["epoch", "zaman"], ek = d.yol === "saatlik";
    d.keys.forEach(function (k) { kol.push(k); if (ek) { kol.push(k + "_min"); kol.push(k + "_max"); } });
    var satir = d.veri.map(function (x) {
      return kol.map(function (c) { return c === "zaman" ? new Date(x.epoch * 1000).toISOString() : (x[c] == null ? "" : x[c]); }).join(",");
    });
    var a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([kol.join(",") + "\n" + satir.join("\n")], { type: "text/csv" }));
    a.download = "neta_duba_" + gunStr(d.sn[0]) + "_" + gunStr(d.sn[1]) + ".csv"; a.click();
  };
  $("rMailBtn").onclick = async function () {
    var d = await hazirla(); if (!d) return;
    var satirlar = ozet(d).map(function (x) {
      return x.n ? "- " + x.s.ad + ": en düşük " + x.mn.toFixed(1) + ", ortalama " + x.ort.toFixed(1) + ", en yüksek " + x.mx.toFixed(1) + " " + x.s.br : "- " + x.s.ad + ": veri yok";
    });
    var govde = "NETA Duba veri özeti\nDönem: " + tarih(d.sn[0]) + " – " + tarih(d.sn[1]) + "\n\n" + satirlar.join("\n") +
      "\n\nCanlı panel ve grafikler: " + location.origin + location.pathname +
      "\n\n(PDF raporu panelden oluşturup bu mesaja ekleyebilirsiniz.)\nNot: Sensörler kalibre edilmemiş düşük maliyetli sensörlerdir.";
    location.href = "mailto:" + encodeURIComponent($("rMail").value.trim()).replace("%40", "@") + "?subject=" + encodeURIComponent("NETA Duba veri raporu") + "&body=" + encodeURIComponent(govde);
  };
})();
