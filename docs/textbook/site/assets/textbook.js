(function () {
  "use strict";

  // コードの色付けは読み込みに失敗しても本文が読めるよう、使える場合だけ行う。
  try { if (window.hljs) { window.hljs.highlightAll(); } } catch (error) { /* 色付けなしで表示する */ }

  // 狭い画面では目次が本文を押し下げるため、最初は閉じておく。
  try {
    var tocDetails = document.getElementById("toc-details");
    if (tocDetails && window.matchMedia("(max-width: 900px)").matches) {
      tocDetails.removeAttribute("open");
    }
  } catch (error) { /* 目次は開いたまま */ }

  var reduceMotion = false;
  try { reduceMotion = window.matchMedia("(prefers-reduced-motion: reduce)").matches; } catch (error) { reduceMotion = false; }

  /**
   * CleaverSpark と WeaponSparkEmitter の計算を2次元（横から見た図）で再現する小さなシミュレーション。
   * 長さはワールド単位で計算し、描くときだけピクセルへ直す。
   */
  function SparkSimulation(canvas, params) {
    this.canvas = canvas;
    this.context = canvas.getContext("2d");
    this.params = params;
    this.particles = [];
    this.glows = [];
    this.worldWidth = 60;
    this.tipX = 6;
    this.direction = 1;
    this.budget = 0;
    this.glowBudget = 0;
    this.running = false;
    this.visible = true;
    this.lastTime = 0;
    this.resize();
  }

  SparkSimulation.prototype.resize = function () {
    var ratio = window.devicePixelRatio || 1;
    var width = Math.max(this.canvas.clientWidth, 200);
    var height = this.canvas.clientHeight || 220;
    this.canvas.width = Math.round(width * ratio);
    this.canvas.height = Math.round(height * ratio);
    this.context.setTransform(ratio, 0, 0, ratio, 0, 0);
    this.width = width;
    this.height = height;
    this.scale = width / this.worldWidth;
    this.floorY = height - 34;
  };

  SparkSimulation.prototype.between = function (a, b) { return a + (b - a) * Math.random(); };

  SparkSimulation.prototype.step = function (dt) {
    var p = this.params;
    dt = Math.min(Math.max(dt, 0), 0.1);
    if (dt <= 0) { return; }
    var drag = Math.exp(-1.5 * dt);
    var alive = [];
    for (var i = 0; i < this.particles.length; i++) {
      var s = this.particles[i];
      s.age += dt;
      if (s.age >= s.life) { continue; }
      s.vy -= p.gravity * dt;
      s.vx *= drag;
      s.vy *= drag;
      s.x += s.vx * dt;
      s.y += s.vy * dt;
      if (s.y < 0 && s.vy < 0) {
        s.y = 0;
        s.vy = -s.vy * p.restitution;
        s.vx *= 0.6;
      }
      alive.push(s);
    }
    this.particles = alive;
    this.glows = this.glows.filter(function (g) { g.age += dt; return g.age < g.life; });

    // 刃先は敵の歩く速さ14単位/秒で左右に往復する。
    var move = 14 * dt * this.direction;
    this.tipX += move;
    if (this.tipX > this.worldWidth - 6) { this.direction = -1; }
    if (this.tipX < 6) { this.direction = 1; }

    var distance = Math.abs(move);
    this.budget += distance * p.rate * Math.random() * 2;
    var count = Math.min(Math.floor(this.budget), 24);
    this.budget = Math.min(this.budget - count, 1);
    // 軸は「上×1 − 引きずる向き×0.7」。その軸のまわりに広がりの角度でばらつかせる。
    var axisAngle = Math.atan2(1, -this.direction * 0.7);
    var spread = p.spread * Math.PI / 180;
    for (var n = 0; n < count && this.particles.length < 256; n++) {
      var angle = axisAngle + (Math.random() * 2 - 1) * spread;
      var speed = this.between(12, 40);
      this.particles.push({
        x: this.tipX - move * Math.random(), y: 0,
        vx: Math.cos(angle) * speed, vy: Math.sin(angle) * speed,
        age: 0, life: this.between(0.22, 0.55), size: this.between(0.14, 0.22)
      });
    }
    this.glowBudget += 40 * dt;
    var glowCount = Math.min(Math.floor(this.glowBudget), 4);
    this.glowBudget = Math.min(this.glowBudget - glowCount, 1);
    for (var g = 0; g < glowCount; g++) {
      this.glows.push({ x: this.tipX, age: 0, life: this.between(0.04, 0.09), size: this.between(0.7, 1.3) });
    }
  };

  SparkSimulation.prototype.toScreenX = function (x) { return x * this.scale; };
  SparkSimulation.prototype.toScreenY = function (y) { return this.floorY - y * this.scale; };

  SparkSimulation.prototype.draw = function () {
    var c = this.context;
    var p = this.params;
    var styles = getComputedStyle(document.documentElement);
    c.globalCompositeOperation = "source-over";
    c.fillStyle = styles.getPropertyValue("--screen").trim() || "#0d111b";
    c.fillRect(0, 0, this.width, this.height);

    // 床と、10単位ごとの目盛り。
    c.strokeStyle = "rgba(200, 208, 224, 0.35)";
    c.lineWidth = 1;
    c.beginPath();
    c.moveTo(0, this.floorY + 0.5);
    c.lineTo(this.width, this.floorY + 0.5);
    c.stroke();
    c.fillStyle = "rgba(200, 208, 224, 0.55)";
    c.font = "11px " + (styles.getPropertyValue("--font-code") || "monospace");
    for (var tick = 0; tick <= this.worldWidth; tick += 10) {
      var tx = this.toScreenX(tick);
      c.fillRect(tx, this.floorY, 1, 6);
      c.fillText(String(tick), tx + 3, this.floorY + 18);
    }

    // 鉈の刃先の位置。
    c.fillStyle = "rgba(200, 208, 224, 0.5)";
    c.fillRect(this.toScreenX(this.tipX) - 1, this.floorY - 26, 2, 26);

    c.globalCompositeOperation = "lighter";
    for (var i = 0; i < this.glows.length; i++) {
      var glow = this.glows[i];
      var glowFade = 1 - glow.age / glow.life;
      var radius = glow.size * 0.5 * this.scale * 2.2;
      var gx = this.toScreenX(glow.x);
      var gy = this.floorY - glow.size * 0.15 * this.scale;
      var gradient = c.createRadialGradient(gx, gy, 0, gx, gy, radius);
      gradient.addColorStop(0, "rgba(255, 235, 170, " + (0.55 * glowFade) + ")");
      gradient.addColorStop(1, "rgba(255, 140, 50, 0)");
      c.fillStyle = gradient;
      c.beginPath();
      c.arc(gx, gy, radius, 0, Math.PI * 2);
      c.fill();
    }

    c.lineCap = "round";
    for (var k = 0; k < this.particles.length; k++) {
      var s = this.particles[k];
      var ratio = s.age / s.life;
      var fade = 1 - ratio * ratio;
      // 色は白っぽい黄色から冷えたオレンジへ。明るさを掛け、1を超えた分は画面と同じく1で止める。
      var r = Math.min(1, (1) * p.brightness * fade);
      var gg = Math.min(1, (0.92 + (0.35 - 0.92) * ratio) * p.brightness * fade);
      var b = Math.min(1, (0.65 + (0.06 - 0.65) * ratio) * p.brightness * fade);
      var headX = this.toScreenX(s.x);
      var headY = this.toScreenY(s.y);
      var tailX = this.toScreenX(s.x - s.vx * p.streak);
      var tailY = this.toScreenY(s.y - s.vy * p.streak);
      c.strokeStyle = "rgb(" + Math.round(r * 255) + "," + Math.round(gg * 255) + "," + Math.round(b * 255) + ")";
      c.lineWidth = Math.max(1, s.size * this.scale);
      c.beginPath();
      c.moveTo(tailX, tailY);
      c.lineTo(headX, headY);
      c.stroke();
    }
    c.globalCompositeOperation = "source-over";
  };

  SparkSimulation.prototype.prewarm = function (seconds) {
    for (var t = 0; t < seconds; t += 1 / 60) { this.step(1 / 60); }
  };

  SparkSimulation.prototype.frame = function (time) {
    if (!this.running) { return; }
    var dt = this.lastTime ? (time - this.lastTime) / 1000 : 1 / 60;
    this.lastTime = time;
    if (this.visible) {
      this.step(dt);
      this.draw();
    }
    var self = this;
    requestAnimationFrame(function (next) { self.frame(next); });
  };

  SparkSimulation.prototype.start = function () {
    if (this.running) { return; }
    this.running = true;
    this.lastTime = 0;
    var self = this;
    requestAnimationFrame(function (time) { self.frame(time); });
  };

  SparkSimulation.prototype.stop = function () { this.running = false; };

  function createSimulation(canvasId, params) {
    var canvas = document.getElementById(canvasId);
    if (!canvas || !canvas.getContext) { return null; }
    var simulation = new SparkSimulation(canvas, params);
    simulation.prewarm(1.2);
    simulation.draw();
    if ("IntersectionObserver" in window) {
      new IntersectionObserver(function (entries) {
        simulation.visible = entries[0].isIntersecting;
      }).observe(canvas);
    }
    window.addEventListener("resize", function () { simulation.resize(); simulation.draw(); });
    return simulation;
  }

  var heroParams = { gravity: 150, spread: 35, streak: 0.04, restitution: 0.35, rate: 4, brightness: 2.2 };
  var hero = createSimulation("hero-canvas", heroParams);
  var heroButton = document.getElementById("hero-toggle");
  if (hero && heroButton) {
    if (reduceMotion) {
      heroButton.textContent = "動かす";
    } else {
      hero.start();
    }
    heroButton.addEventListener("click", function () {
      if (hero.running) {
        hero.stop();
        heroButton.textContent = "動かす";
      } else {
        hero.start();
        heroButton.textContent = "一時停止";
      }
    });
  }

  var labParams = { gravity: 150, spread: 35, streak: 0.04, restitution: 0.35, rate: 4, brightness: 2.2 };
  var lab = createSimulation("lab-canvas", labParams);
  var sliders = [
    { id: "lab-gravity", key: "gravity", format: function (v) { return v.toFixed(0); } },
    { id: "lab-spread", key: "spread", format: function (v) { return v.toFixed(0) + "度"; } },
    { id: "lab-streak", key: "streak", format: function (v) { return v.toFixed(3) + "秒"; } },
    { id: "lab-bounce", key: "restitution", format: function (v) { return v.toFixed(2); } },
    { id: "lab-rate", key: "rate", format: function (v) { return v.toFixed(1) + "個/単位"; } },
    { id: "lab-bright", key: "brightness", format: function (v) { return v.toFixed(1) + "倍"; } }
  ];
  sliders.forEach(function (slider) {
    var input = document.getElementById(slider.id);
    var output = document.getElementById(slider.id + "-value");
    if (!input || !output) { return; }
    var update = function () {
      var value = parseFloat(input.value);
      labParams[slider.key] = value;
      output.textContent = slider.format(value);
      if (lab && !lab.running) { lab.draw(); }
    };
    input.addEventListener("input", update);
    update();
  });
  if (lab && !reduceMotion) { lab.start(); }
})();
