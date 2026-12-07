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

  var SvgNs = "http://www.w3.org/2000/svg";

  function make(name, attributes, parent) {
    var element = document.createElementNS(SvgNs, name);
    for (var key in attributes) {
      if (Object.prototype.hasOwnProperty.call(attributes, key)) {
        element.setAttribute(key, attributes[key]);
      }
    }
    if (parent) { parent.appendChild(element); }
    return element;
  }

  function text(x, y, content, className, parent) {
    var element = make("text", { x: x, y: y, "class": className || "ink" }, parent);
    element.textContent = content;
    return element;
  }

  /**
   * 「0,0 0.6,0.35 1,1」のような文字をキーの配列に直す。読めない書き方なら null を返す。
   */
  function parseKeys(source) {
    var trimmed = source.trim();
    if (trimmed === "") { return []; }
    var parts = trimmed.split(/\s+/);
    var keys = [];
    for (var index = 0; index < parts.length; index++) {
      var pair = parts[index].split(",");
      if (pair.length !== 2 || pair[0] === "" || pair[1] === "") { return null; }
      keys.push({ input: Number(pair[0]), output: Number(pair[1]) });
    }
    return keys;
  }

  /**
   * TimeCurve::Create と同じ順番で確かめ、だめな理由を返す。正しければ空の文字。
   */
  function validateKeys(keys) {
    if (keys.length === 0) { return ""; }
    var last = keys[keys.length - 1];
    if (keys[0].input !== 0 || keys[0].output !== 0 || last.input !== 1 || last.output !== 1) {
      return "両端は (0,0) と (1,1) にする決まりです";
    }
    for (var index = 1; index < keys.length; index++) {
      var key = keys[index];
      var previous = keys[index - 1];
      if (!isFinite(key.input) || !isFinite(key.output)) {
        return (index + 1) + "番目の点が数になっていません";
      }
      if (key.input <= previous.input) {
        return (index + 1) + "番目の点の input が、前の点の input より大きくありません（同じ時刻に2つの姿勢ができてしまう）";
      }
      if (key.output < previous.output) {
        return (index + 1) + "番目の点の output が、前の点より小さくなっています（アニメーションが巻き戻ってしまう）";
      }
    }
    return "";
  }

  /**
   * TimeCurve::Interpolate と同じ計算。from の列で value に初めて届く区間を探し、to の列を比例で求める。
   */
  function interpolate(keys, value, from, to) {
    value = Math.min(Math.max(value, 0), 1);
    if (keys.length === 0) { return value; }
    var right = 0;
    while (right < keys.length && keys[right][from] < value) { right++; }
    if (right === keys.length) { return keys[keys.length - 1][to]; }
    if (right === 0 || keys[right][from] === value) { return keys[right][to]; }
    var left = keys[right - 1];
    var fraction = (value - left[from]) / (keys[right][from] - left[from]);
    return left[to] + (keys[right][to] - left[to]) * fraction;
  }

  function evaluate(keys, progress) { return interpolate(keys, progress, "input", "output"); }
  function inverseEvaluate(keys, phase) { return interpolate(keys, phase, "output", "input"); }

  // ---------------------------------------------------------------- キーの確かめ

  Array.prototype.forEach.call(document.querySelectorAll("[data-validator]"), function (root) {
    var input = root.querySelector("input");
    var result = root.querySelector(".validator-result");
    function update() {
      var keys = parseKeys(input.value);
      if (keys === null) {
        result.className = "validator-result ng";
        result.textContent = "×　読めません。「input,output」を空白で区切って書いてください";
        return;
      }
      var error = validateKeys(keys);
      if (error === "") {
        result.className = "validator-result ok";
        result.textContent = keys.length === 0 ? "○　キーが空なので等速として使えます" : "○　カーブとして使えます";
      } else {
        result.className = "validator-result ng";
        result.textContent = "×　" + error;
      }
    }
    input.addEventListener("input", update);
    Array.prototype.forEach.call(root.querySelectorAll("[data-example]"), function (button) {
      button.addEventListener("click", function () {
        input.value = button.getAttribute("data-example");
        update();
      });
    });
    update();
  });

  // ---------------------------------------------------------------- カーブの実験パネル

  var GraphLeft = 44;
  var GraphBottom = 262;
  var GraphSize = 210;
  function graphX(value) { return GraphLeft + GraphSize * value; }
  function graphY(value) { return GraphBottom - GraphSize * value; }

  /**
   * 腕の角度（真上を0度、前へ倒す向きを正）を、クリップの位相から模式的に決める。
   * 本物のモーションの形ではなく、「振り上げ → 振り下ろし → 立て直し」の順番だけをまねている。
   */
  function armAngle(phase) {
    var WindupEnd = 0.35;
    var SwingEnd = 0.52;
    if (phase <= WindupEnd) { return 150 - 190 * (phase / WindupEnd); }
    if (phase <= SwingEnd) { return -40 + 175 * ((phase - WindupEnd) / (SwingEnd - WindupEnd)); }
    return 135 + 15 * ((phase - SwingEnd) / (1 - SwingEnd));
  }

  function Playground(root) {
    this.root = root;
    this.duration = Number(root.getAttribute("data-duration") || "1");
    var hitbox = root.getAttribute("data-hitbox");
    this.hitbox = hitbox ? hitbox.split(",").map(Number) : null;
    this.showArms = root.getAttribute("data-arms") === "1";
    this.keys = [];
    this.progress = 0;
    this.playing = false;
    this.holdTime = 0;
    this.lastTime = 0;
    this.build();
    var selected = root.querySelector(".presets button.on") || root.querySelector(".presets button");
    this.selectPreset(selected);
  }

  Playground.prototype.build = function () {
    var self = this;
    var views = document.createElement("div");
    views.className = "views";
    this.root.appendChild(views);

    // 左：グラフ
    var graph = make("svg", { viewBox: "0 0 300 300", role: "img", "aria-label": "経過の割合とクリップの位置の関係を表すグラフ" }, views);
    for (var tick = 0; tick <= 4; tick++) {
      var value = tick / 4;
      make("line", { x1: graphX(0), y1: graphY(value), x2: graphX(1), y2: graphY(value), "class": "stroke-rule", "stroke-width": 1 }, graph);
      make("line", { x1: graphX(value), y1: graphY(0), x2: graphX(value), y2: graphY(1), "class": "stroke-rule", "stroke-width": 1 }, graph);
    }
    this.bandY = make("rect", { "class": "fill-hit-soft", opacity: 0.9 }, graph);
    this.bandX = make("rect", { "class": "fill-hit-soft", opacity: 0.9 }, graph);
    make("line", { x1: graphX(0), y1: graphY(0), x2: graphX(1), y2: graphY(0), "class": "stroke-ink", "stroke-width": 1.5 }, graph);
    make("line", { x1: graphX(0), y1: graphY(0), x2: graphX(0), y2: graphY(1), "class": "stroke-ink", "stroke-width": 1.5 }, graph);
    make("line", { x1: graphX(0), y1: graphY(0), x2: graphX(1), y2: graphY(1), "class": "stroke-muted", "stroke-width": 1.5, "stroke-dasharray": "5 4" }, graph);
    text(graphX(0) - 6, graphY(0) + 16, "0", "muted-fill small", graph);
    text(graphX(1) - 4, graphY(0) + 16, "1", "muted-fill small", graph);
    text(graphX(0) - 14, graphY(1) + 4, "1", "muted-fill small", graph);
    text(graphX(0.5) - 70, 292, "経過の割合（再生時刻÷長さ）", "muted-fill small", graph);
    var yLabel = text(14, graphY(0.5) + 60, "クリップの位置（位相）", "muted-fill small", graph);
    yLabel.setAttribute("transform", "rotate(-90 14 " + (graphY(0.5) + 60) + ")");
    // 点線の説明は、どのプリセットのカーブも通らない左上の隅に凡例として置く。
    make("line", { x1: graphX(0.04), y1: graphY(0.93), x2: graphX(0.14), y2: graphY(0.93), "class": "stroke-muted", "stroke-width": 1.5, "stroke-dasharray": "5 4" }, graph);
    text(graphX(0.17), graphY(0.93) + 4, "等速", "muted-fill small", graph);
    this.curveLine = make("polyline", { "class": "stroke-accent fill-none", "stroke-width": 3, "stroke-linejoin": "round" }, graph);
    this.guideX = make("line", { "class": "stroke-accent", "stroke-width": 1, "stroke-dasharray": "3 3" }, graph);
    this.guideY = make("line", { "class": "stroke-accent", "stroke-width": 1, "stroke-dasharray": "3 3" }, graph);
    this.dot = make("circle", { r: 6, "class": "fill-accent" }, graph);

    // 右：クリップの位置の帯と、腕の模式図
    var side = document.createElement("div");
    side.className = "side";
    views.appendChild(side);
    var bars = make("svg", { viewBox: "0 0 300 96", role: "img", "aria-label": "等速と緩急ありのクリップの位置を比べる帯" }, side);
    this.bars = [];
    var labels = ["等速", "緩急あり"];
    for (var row = 0; row < 2; row++) {
      var top = 14 + row * 42;
      text(0, top + 13, labels[row], "ink small bold", bars);
      make("rect", { x: 60, y: top, width: 230, height: 18, rx: 4, "class": "fill-rule" }, bars);
      var band = make("rect", { x: 60, y: top, width: 0, height: 18, "class": "fill-hit", opacity: 0.35 }, bars);
      var fill = make("rect", { x: 60, y: top + 4, width: 0, height: 10, rx: 3, "class": row === 0 ? "muted-fill" : "fill-accent" }, bars);
      var caption = text(60, top + 33, "", "muted-fill small", bars);
      this.bars.push({ band: band, fill: fill, caption: caption });
    }

    if (this.showArms) {
      var arms = make("svg", { viewBox: "0 0 300 150", role: "img", "aria-label": "等速と緩急ありで鉈を振る様子の模式図" }, side);
      this.arms = [];
      for (var figure = 0; figure < 2; figure++) {
        var centerX = 80 + figure * 140;
        make("circle", { cx: centerX, cy: 38, r: 11, "class": "fill-none stroke-ink", "stroke-width": 2 }, arms);
        make("line", { x1: centerX, y1: 50, x2: centerX, y2: 104, "class": "stroke-ink", "stroke-width": 2.5 }, arms);
        make("line", { x1: centerX, y1: 104, x2: centerX - 12, y2: 134, "class": "stroke-ink", "stroke-width": 2.5 }, arms);
        make("line", { x1: centerX, y1: 104, x2: centerX + 12, y2: 134, "class": "stroke-ink", "stroke-width": 2.5 }, arms);
        var arm = make("line", { "class": "stroke-ink", "stroke-width": 3, "stroke-linecap": "round" }, arms);
        var blade = make("line", { "stroke-width": 7, "stroke-linecap": "round" }, arms);
        text(centerX - 22, 148, labels[figure], "ink small bold", arms);
        this.arms.push({ centerX: centerX, arm: arm, blade: blade });
      }
    }

    var note = document.createElement("p");
    note.className = "note";
    note.textContent = this.showArms
      ? "赤い帯と赤い刃は、当たり判定（Hitbox）が有効な間です。人の動きは順番だけをまねた模式図です。"
      : "点線は等速（カーブ無し）。青い線が今のカーブです。";
    side.appendChild(note);

    // 下：操作
    var controls = document.createElement("div");
    controls.className = "controls-row";
    this.root.appendChild(controls);
    this.playButton = document.createElement("button");
    this.playButton.type = "button";
    this.playButton.textContent = "▶ 再生";
    controls.appendChild(this.playButton);
    this.slider = document.createElement("input");
    this.slider.type = "range";
    this.slider.min = "0";
    this.slider.max = "1000";
    this.slider.value = "0";
    this.slider.setAttribute("aria-label", "経過の割合");
    controls.appendChild(this.slider);
    this.readout = document.createElement("div");
    this.readout.className = "readout";
    this.readout.setAttribute("aria-live", "off");
    this.root.appendChild(this.readout);

    this.playButton.addEventListener("click", function () {
      if (self.playing) { self.stop(); } else { self.start(); }
    });
    this.slider.addEventListener("input", function () {
      self.stop();
      self.progress = Number(self.slider.value) / 1000;
      self.draw();
    });
    Array.prototype.forEach.call(this.root.querySelectorAll(".presets button"), function (button) {
      button.addEventListener("click", function () { self.selectPreset(button); });
    });
  };

  Playground.prototype.selectPreset = function (button) {
    if (!button) { return; }
    Array.prototype.forEach.call(this.root.querySelectorAll(".presets button"), function (other) {
      other.classList.toggle("on", other === button);
    });
    this.keys = parseKeys(button.getAttribute("data-keys") || "") || [];
    var points = [];
    var drawKeys = this.keys.length ? this.keys : [{ input: 0, output: 0 }, { input: 1, output: 1 }];
    for (var index = 0; index < drawKeys.length; index++) {
      points.push(graphX(drawKeys[index].input) + "," + graphY(drawKeys[index].output));
    }
    this.curveLine.setAttribute("points", points.join(" "));
    this.updateBands();
    this.draw();
  };

  Playground.prototype.updateBands = function () {
    if (!this.hitbox) {
      this.bandX.setAttribute("width", 0);
      this.bandY.setAttribute("height", 0);
      return;
    }
    // 当たり判定の区間はクリップの秒で決まっているので、縦軸の帯は固定、横軸の帯はカーブを逆にたどって求める。
    var phaseStart = this.hitbox[0] / this.duration;
    var phaseEnd = this.hitbox[1] / this.duration;
    var start = inverseEvaluate(this.keys, phaseStart);
    var end = inverseEvaluate(this.keys, phaseEnd);
    this.bandY.setAttribute("x", graphX(0));
    this.bandY.setAttribute("y", graphY(phaseEnd));
    this.bandY.setAttribute("width", graphX(end) - graphX(0));
    this.bandY.setAttribute("height", graphY(phaseStart) - graphY(phaseEnd));
    this.bandX.setAttribute("x", graphX(start));
    this.bandX.setAttribute("y", graphY(phaseEnd));
    this.bandX.setAttribute("width", graphX(end) - graphX(start));
    this.bandX.setAttribute("height", graphY(0) - graphY(phaseEnd));
    // 帯の行：等速なら区間はそのまま、緩急ありなら逆にたどった再生時刻の区間になる。
    var spans = [[phaseStart, phaseEnd], [start, end]];
    for (var row = 0; row < 2; row++) {
      this.bars[row].band.setAttribute("x", 60 + 230 * spans[row][0]);
      this.bars[row].band.setAttribute("width", 230 * (spans[row][1] - spans[row][0]));
    }
  };

  Playground.prototype.isHit = function (phase) {
    if (!this.hitbox) { return false; }
    var seconds = phase * this.duration;
    return seconds >= this.hitbox[0] && seconds < this.hitbox[1];
  };

  Playground.prototype.draw = function () {
    var progress = this.progress;
    var phase = evaluate(this.keys, progress);
    this.dot.setAttribute("cx", graphX(progress));
    this.dot.setAttribute("cy", graphY(phase));
    this.guideX.setAttribute("x1", graphX(progress));
    this.guideX.setAttribute("x2", graphX(progress));
    this.guideX.setAttribute("y1", graphY(0));
    this.guideX.setAttribute("y2", graphY(phase));
    this.guideY.setAttribute("x1", graphX(0));
    this.guideY.setAttribute("x2", graphX(progress));
    this.guideY.setAttribute("y1", graphY(phase));
    this.guideY.setAttribute("y2", graphY(phase));
    this.slider.value = String(Math.round(progress * 1000));

    // 帯は「再生時刻の軸」に置いた区間なので、どちらの行も塗る長さは経過の割合にそろえる。
    var phases = [progress, phase];
    for (var row = 0; row < 2; row++) {
      this.bars[row].fill.setAttribute("width", 230 * progress);
      this.bars[row].caption.textContent = "見せている位置：クリップの " + (phases[row] * this.duration).toFixed(2) + " 秒";
    }
    if (this.arms) {
      for (var figure = 0; figure < 2; figure++) {
        var item = this.arms[figure];
        var angle = armAngle(phases[figure]) * Math.PI / 180;
        var shoulderX = item.centerX;
        var shoulderY = 58;
        var elbowX = shoulderX + 30 * Math.sin(angle);
        var elbowY = shoulderY - 30 * Math.cos(angle);
        var tipX = shoulderX + 52 * Math.sin(angle);
        var tipY = shoulderY - 52 * Math.cos(angle);
        item.arm.setAttribute("x1", shoulderX);
        item.arm.setAttribute("y1", shoulderY);
        item.arm.setAttribute("x2", elbowX);
        item.arm.setAttribute("y2", elbowY);
        item.blade.setAttribute("x1", elbowX);
        item.blade.setAttribute("y1", elbowY);
        item.blade.setAttribute("x2", tipX);
        item.blade.setAttribute("y2", tipY);
        item.blade.setAttribute("class", this.isHit(phases[figure]) ? "stroke-hit" : "stroke-muted");
      }
    }
    this.readout.textContent = "再生時刻 " + (progress * this.duration).toFixed(2) + " 秒 ／ 長さ " + this.duration.toFixed(2) +
      " 秒　→　緩急ありで見せる位置：クリップの " + (phase * this.duration).toFixed(2) + " 秒（位相 " + phase.toFixed(3) + "）";
  };

  Playground.prototype.start = function () {
    var self = this;
    if (this.progress >= 1) { this.progress = 0; }
    this.playing = true;
    this.holdTime = 0;
    this.lastTime = 0;
    this.playButton.textContent = "❚❚ 一時停止";
    requestAnimationFrame(function (time) { self.frame(time); });
  };

  Playground.prototype.stop = function () {
    this.playing = false;
    this.playButton.textContent = "▶ 再生";
  };

  Playground.prototype.frame = function (time) {
    var self = this;
    if (!this.playing) { return; }
    var deltaSeconds = this.lastTime ? Math.min((time - this.lastTime) / 1000, 0.1) : 0;
    this.lastTime = time;
    if (this.progress >= 1) {
      // 最後の姿勢を少し見せてから、最初に戻ってくり返す。
      this.holdTime += deltaSeconds;
      if (this.holdTime > 0.8) { this.progress = 0; this.holdTime = 0; }
    } else {
      this.progress = Math.min(this.progress + deltaSeconds / this.duration, 1);
    }
    this.draw();
    requestAnimationFrame(function (next) { self.frame(next); });
  };

  Array.prototype.forEach.call(document.querySelectorAll("[data-playground]"), function (root) {
    try { new Playground(root); } catch (error) { /* パネルが作れなくても本文は読める */ }
  });
})();
