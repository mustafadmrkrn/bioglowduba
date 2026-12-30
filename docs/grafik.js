// NETA Duba · geçmiş grafikleri (Firebase'den okur)
(function () {
  var SERIES = [
    { k: "t",  ad: "Hava sıcaklığı",       br: "°C",  renk: "#f87171" },
    { k: "sw", ad: "Su sıcaklığı",         br: "°C",  renk: "#22d3ee" },
    { k: "h",  ad: "Bağıl nem",            br: "%",   renk: "#38bdf8" },
    { k: "p",  ad: "Hava basıncı",         br: "hPa", renk: "#a78bfa" },
    { k: "tb", ad: "Su berraklığı",        br: "%",   renk: "#34d399" },
    { k: "w",  ad: "Titreşim indeksi",     br: "",    renk: "#fbbf24" },
    { k: "d",  ad: "Su seviyesi (mesafe)", br: "cm",  renk: "#2dd4bf" }
  ];
  var ARALIK = {
    gun:   { yol: "olcumler", adet: 1440, saat: 24,  kopma: 600,   ad: "24 saat" },
    hafta: { yol: "saatlik",  adet: 168,  saat: 168, kopma: 10800, ad: "7 gün" },
    ay:    { yol: "saatlik",  adet: 720,  saat: 720, kopma: 10800, ad: "30 gün" }
  };
  var secili = "gun", veri = [];
  var $ = function (id) { return document.getElementById(id); };
  var pad = function (n) { return String(n).padStart(2, "0"); };
  function zaman(e, saatGoster) {
    var d = new Date(e * 1000);
    var gm = pad(d.getDate()) + "." + pad(d.getMonth() + 1);
    return saatGoster ? gm + " " + pad(d.getHours()) + ":" + pad(d.getMinutes()) : gm;
  }

  async function yukle() {
    var a = ARALIK[secili];
    $("gDurum").textContent = "Yükleniyor…";
    var url = FB_URL + "/duba/" + a.yol + ".json?orderBy=%22$key%22&limitToLast=" + a.adet;
    try {
      var r = await fetch(url, { cache: "no-store" });
      var o = await r.json();
      veri = o ? Object.values(o).filter(function (x) { return x && x.epoch; }).sort(function (x, y) { return x.epoch - y.epoch; }) : [];
    } catch (e) { veri = []; }
    var alt = Date.now() / 1000 - a.saat * 3600;
    veri = veri.filter(function (x) { return x.epoch >= alt; });
    if (veri.length) {
      $("gDurum").textContent = veri.length + (a.yol === "saatlik" ? " saatlik özet · " : " ölçüm · ") + zaman(veri[0].epoch, true) + " → " + zaman(veri[veri.length - 1].epoch, true);
    } else {
      $("gDurum").textContent = a.yol === "saatlik"
        ? "Henüz saatlik özet yok. Cihaz her saat başında bir özet kaydeder, ilk özet en geç 1 saat içinde gelir."
        : "Bu aralıkta kayıtlı ölçüm yok.";
    }
    ciz();
  }

  function ciz() {
    var a = ARALIK[secili], g = $("gGrid");
    g.innerHTML = "";
    var saatlik = a.yol === "saatlik";
    SERIES.forEach(function (s) {
      var n = veri.filter(function (x) { return x[s.k] != null; });
      var c = document.createElement("div");
      c.className = "gcard";
      if (!n.length) {
        c.innerHTML = '<div class="glbl"><span>' + s.ad + '</span></div><div class="gsub">Veri yok</div>';
        g.appendChild(c); return;
      }
      var vals = [], i;
      n.forEach(function (x) {
        vals.push(x[s.k]);
        if (saatlik && x[s.k + "_min"] != null) { vals.push(x[s.k + "_min"]); vals.push(x[s.k + "_max"]); }
      });
      var mn = Math.min.apply(null, vals), mx = Math.max.apply(null, vals);
      var r = (mx - mn) || 1;
      var t0 = n[0].epoch, t1 = n[n.length - 1].epoch, dt = (t1 - t0) || 1;
      var X = function (e) { return ((e - t0) / dt * 400).toFixed(1); };
      var Y = function (v) { return (136 - (v - mn) / r * 116).toFixed(1); };
      var svg = "";
      // kopukluklarda çizgiyi böl
      var seg = [[]];
      n.forEach(function (x, idx) {
        if (idx > 0 && x.epoch - n[idx - 1].epoch > a.kopma) seg.push([]);
        seg[seg.length - 1].push(x);
      });
      seg.forEach(function (sg) {
        if (saatlik && sg[0][s.k + "_min"] != null && sg.length > 1) {
          var ust = sg.map(function (x) { return X(x.epoch) + "," + Y(x[s.k + "_max"]); });
          var alt = sg.slice().reverse().map(function (x) { return X(x.epoch) + "," + Y(x[s.k + "_min"]); });
          svg += '<polygon points="' + ust.concat(alt).join(" ") + '" fill="' + s.renk + '" opacity=".18"/>';
        }
        var pts = sg.map(function (x) { return X(x.epoch) + "," + Y(x[s.k]); });
        if (sg.length === 1) {
          svg += '<circle cx="' + X(sg[0].epoch) + '" cy="' + Y(sg[0][s.k]) + '" r="2.2" fill="' + s.renk + '"/>';
        } else {
          svg += '<polyline points="' + pts.join(" ") + '" fill="none" stroke="' + s.renk + '" stroke-width="1.6" vector-effect="non-scaling-stroke"/>';
        }
      });
      var toplam = 0; n.forEach(function (x) { toplam += x[s.k]; });
      var son = n[n.length - 1][s.k];
      var dec = (mx - mn) < 5 ? 2 : 1;
      c.innerHTML =
        '<div class="glbl"><span>' + s.ad + '</span><b>' + son.toFixed(1) + " " + s.br + '</b></div>' +
        '<div class="gplot"><div class="gy"><span>' + mx.toFixed(dec) + '</span><span>' + mn.toFixed(dec) + '</span></div>' +
        '<svg viewBox="0 0 400 150" preserveAspectRatio="none">' +
        '<line x1="0" y1="20" x2="400" y2="20" stroke="#1e2b45" stroke-width="1" vector-effect="non-scaling-stroke"/>' +
        '<line x1="0" y1="136" x2="400" y2="136" stroke="#1e2b45" stroke-width="1" vector-effect="non-scaling-stroke"/>' + svg + '</svg></div>' +
        '<div class="gx"><span>' + zaman(t0, secili === "gun") + '</span><span>' + zaman(t1, secili === "gun") + '</span></div>' +
        '<div class="gsub">En düşük <b>' + mn.toFixed(1) + '</b> · ortalama <b>' + (toplam / n.length).toFixed(1) + '</b> · en yüksek <b>' + mx.toFixed(1) + '</b> ' + s.br + '</div>';
      g.appendChild(c);
    });
  }

  function csv() {
    if (!veri.length) return;
    var al = ["epoch", "zaman"];
    var anahtar = {};
    veri.forEach(function (x) { Object.keys(x).forEach(function (k) { anahtar[k] = 1; }); });
    Object.keys(anahtar).sort().forEach(function (k) { if (k !== "epoch") al.push(k); });
    var satir = veri.map(function (x) {
      return al.map(function (k) { return k === "zaman" ? new Date(x.epoch * 1000).toISOString() : (x[k] == null ? "" : x[k]); }).join(",");
    });
    var blob = new Blob([al.join(",") + "\n" + satir.join("\n")], { type: "text/csv" });
    var l = document.createElement("a");
    l.href = URL.createObjectURL(blob);
    l.download = "duba_" + secili + ".csv";
    l.click();
  }

  document.querySelectorAll("#grafikler [data-r]").forEach(function (b) {
    b.onclick = function () {
      document.querySelectorAll("#grafikler [data-r]").forEach(function (x) { x.classList.remove("on"); });
      b.classList.add("on"); secili = b.dataset.r; yukle();
    };
  });
  $("gCsv").onclick = csv;
  yukle();
  setInterval(yukle, 60000);
})();
