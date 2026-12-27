// The price curve. Dragging the line reshapes it; dragging elsewhere moves through time.
import type { Engine, State } from './engine';
import { dollars, short, signed } from './format';
import { futureName } from './futures';
import { optionName } from './options';

const PAD = { left: 70, right: 12, top: 16, bottom: 26 };
const GRAB_DISTANCE = 14; // pixels from the line that count as grabbing it
const DRAG_START = 4; // pixels of movement before a press becomes a reshape
const TOP_PRICE = 100_000_000; // $1,000,000, the same limit as the C++

type Gesture =
  | { kind: 'none' }
  | { kind: 'scrub' }
  | { kind: 'draw'; day: number; cents: number }
  | { kind: 'grab'; day: number; startY: number; reshaping: boolean };

interface Range {
  low: number;
  high: number;
}

export class Chart {
  private state?: State;
  private hideFuture = false;
  private gesture: Gesture = { kind: 'none' };
  private range: Range = { low: 0, high: 1 };
  private hover?: number;
  tool: 'bend' | 'draw' = 'bend';
  private zoom = 1; // extra space above and below, set with the mouse wheel
  private pointer = { x: 0, y: 0 };
  private samsSide = false; // Sam's view: buys and sales swap, and the average is Sam's

  constructor(
    private canvas: HTMLCanvasElement,
    private engine: Engine,
    private radius: () => number,
  ) {
    canvas.addEventListener('pointerdown', (e) => this.down(e));
    canvas.addEventListener('pointermove', (e) => this.move(e));
    canvas.addEventListener('pointerup', () => this.up());
    canvas.addEventListener('pointercancel', () => this.up());
    canvas.addEventListener('wheel', (e) => {
      e.preventDefault();
      this.zoom = Math.min(200, Math.max(1, this.zoom * Math.exp(e.deltaY * 0.0015)));
      this.draw();
    });
    canvas.addEventListener('pointerleave', () => {
      this.hover = undefined;
      this.draw();
    });
    new ResizeObserver(() => this.draw()).observe(canvas);
  }

  update(state: State, hideFuture: boolean, samsSide: boolean) {
    this.samsSide = samsSide;
    this.state = state;
    this.hideFuture = hideFuture;
    this.draw();
  }

  // Only your own view has these: Sam never owes anything or holds options.
  private marginLines(state: State) {
    const me = state.traders[0];
    return this.samsSide ? [] : [me.marginAbove, me.marginBelow].filter((price) => price > 0);
  }

  // Prices your open options and futures are measured from.
  private levels(state: State) {
    if (this.samsSide) return [];
    return [...state.options.map((option) => option.strike), ...state.futures.map((future) => future.entry)];
  }

  private lastShown(state: State) {
    return this.hideFuture ? state.day : state.prices.length - 1;
  }

  private x(day: number) {
    const width = this.canvas.clientWidth - PAD.left - PAD.right;
    return PAD.left + (width * day) / (this.state!.prices.length - 1);
  }

  private dayAt(x: number) {
    const width = this.canvas.clientWidth - PAD.left - PAD.right;
    const last = this.state!.prices.length - 1;
    return Math.min(last, Math.max(0, Math.round(((x - PAD.left) / width) * last)));
  }

  private y(cents: number) {
    const height = this.canvas.clientHeight - PAD.top - PAD.bottom;
    return PAD.top + height * (1 - (cents - this.range.low) / (this.range.high - this.range.low));
  }

  private centsAt(y: number) {
    const height = this.canvas.clientHeight - PAD.top - PAD.bottom;
    return Math.round(this.range.low + (1 - (y - PAD.top) / height) * (this.range.high - this.range.low));
  }

  private onLine(x: number, y: number) {
    const day = this.dayAt(x);
    return day <= this.lastShown(this.state!) && Math.abs(y - this.y(this.state!.prices[day])) <= GRAB_DISTANCE;
  }

  // True while the curve itself is being changed.
  private editing() {
    return this.gesture.kind === 'draw' || (this.gesture.kind === 'grab' && this.gesture.reshaping);
  }

  // Holding the pointer past the top or bottom keeps stretching the scale, faster
  // the further past it is, so there is no ceiling to run into.
  private lastFrame = 0;
  private stretch = (now: number) => {
    if (this.gesture.kind === 'none') return;
    // Measured in seconds, so it climbs at the same speed on every screen.
    const seconds = Math.min(0.1, (now - (this.lastFrame || now)) / 1000);
    this.lastFrame = now;
    if (this.editing()) {
      const above = PAD.top - this.pointer.y;
      const below = this.pointer.y - (this.canvas.clientHeight - PAD.bottom);
      const span = this.range.high - this.range.low;
      if (above > 0 && this.range.high < TOP_PRICE) {
        this.range.high = Math.min(TOP_PRICE, this.range.high + span * (Math.exp(Math.min(4, above / 20) * seconds) - 1));
        this.apply();
      } else if (below > 0 && this.range.low > 0) {
        this.range.low = Math.max(0, this.range.low - span * (Math.exp(Math.min(4, below / 20) * seconds) - 1));
        this.apply();
      }
    }
    requestAnimationFrame(this.stretch);
  };

  // Sends the price under the pointer to the C++.
  private apply() {
    const g = this.gesture;
    const cents = Math.min(TOP_PRICE, Math.max(100, this.centsAt(this.pointer.y)));
    if (g.kind === 'grab') {
      this.engine.dragPrice(g.day, cents, this.radius());
    } else if (g.kind === 'draw') {
      const day = this.dayAt(this.pointer.x);
      this.engine.paint(g.day, g.cents, day, cents);
      g.day = day;
      g.cents = cents;
    }
  }

  private down(e: PointerEvent) {
    if (!this.state || e.button !== 0) return;
    this.canvas.setPointerCapture(e.pointerId);
    this.pointer = { x: e.offsetX, y: e.offsetY };
    const onAxis = e.offsetY > this.canvas.clientHeight - PAD.bottom; // the strip under the plot
    if (this.tool === 'draw' && !onAxis) {
      const cents = Math.min(TOP_PRICE, Math.max(100, this.centsAt(e.offsetY)));
      this.gesture = { kind: 'draw', day: this.dayAt(e.offsetX), cents };
      this.apply();
    } else if (this.tool === 'bend' && this.onLine(e.offsetX, e.offsetY)) {
      this.gesture = { kind: 'grab', day: this.dayAt(e.offsetX), startY: e.offsetY, reshaping: false };
    } else {
      this.gesture = { kind: 'scrub' };
      this.engine.setDay(this.dayAt(e.offsetX));
    }
    this.lastFrame = 0;
    requestAnimationFrame(this.stretch);
  }

  private move(e: PointerEvent) {
    if (!this.state) return;
    this.pointer = { x: e.offsetX, y: e.offsetY };
    const g = this.gesture;
    if (g.kind === 'scrub') {
      this.engine.setDay(this.dayAt(e.offsetX));
    } else if (g.kind === 'draw') {
      this.apply();
    } else if (g.kind === 'grab') {
      if (!g.reshaping && Math.abs(e.offsetY - g.startY) < DRAG_START) return;
      if (!g.reshaping) {
        g.reshaping = true;
        this.engine.beginDrag();
      }
      this.apply();
    } else {
      this.hover = this.dayAt(e.offsetX);
      this.canvas.style.cursor = this.tool === 'draw' ? 'crosshair'
        : this.onLine(e.offsetX, e.offsetY) ? 'ns-resize' : 'ew-resize';
      this.draw();
    }
  }

  private up() {
    const g = this.gesture;
    this.gesture = { kind: 'none' };
    if (g.kind === 'draw') {
      this.draw(); // fit the scale to the new curve
    } else if (g.kind === 'grab') {
      if (g.reshaping) {
        this.engine.endDrag();
        this.draw();
      } else {
        this.engine.setDay(g.day); // a click on the line, not a drag
      }
    }
  }

  redraw() {
    this.draw();
  }

  private draw() {
    const state = this.state;
    const ratio = window.devicePixelRatio || 1;
    const width = this.canvas.clientWidth;
    const height = this.canvas.clientHeight;
    if (!state || width === 0) return;
    this.canvas.width = width * ratio;
    this.canvas.height = height * ratio;
    const ctx = this.canvas.getContext('2d')!;
    ctx.scale(ratio, ratio);
    const style = getComputedStyle(this.canvas);
    const colour = (name: string) => style.getPropertyValue(name).trim();
    const ink = colour('--ink');
    const muted = colour('--muted');

    const last = this.lastShown(state);
    // Keep the scale still while editing, so the line stays under the pointer.
    if (!this.editing()) {
      const shown = state.prices.slice(0, last + 1);
      const low = Math.min(...shown);
      let high = Math.max(...shown);
      // Make room for margin lines, strikes and entries, unless one is so far away it
      // would flatten the curve.
      let bottom = low;
      for (const level of [...this.marginLines(state), ...this.levels(state)]) {
        if (level > high && level <= high * 3) high = level;
        if (level < bottom && level >= low / 3) bottom = level;
      }
      const room = Math.max(1000, (high - bottom) * 0.35) * this.zoom;
      this.range = { low: Math.max(0, bottom - room), high: high + room };
    }

    ctx.font = "12px 'Sniglet', sans-serif";
    ctx.textBaseline = 'middle';
    for (let i = 0; i <= 3; i++) {
      const cents = this.range.low + ((this.range.high - this.range.low) * i) / 3;
      const y = this.y(cents);
      this.line(ctx, PAD.left, y, width - PAD.right, y, colour('--line'), 1);
      ctx.fillStyle = muted;
      ctx.fillText(short(cents), 8, y);
    }

    const me = state.traders[this.samsSide ? 1 : 0];
    if (me.shares !== 0) {
      const y = this.y(me.averageCost);
      this.line(ctx, PAD.left, y, width - PAD.right, y, '#ffa100', 2);
      ctx.fillStyle = colour('--average');
      const label = this.samsSide ? "Sam's average" : me.shares < 0 ? 'you sold at' : 'your average';
      ctx.fillText(label, width - PAD.right - 80, y - 9);
    }

    for (const margin of this.marginLines(state)) {
      ctx.fillStyle = colour('--loss');
      ctx.textAlign = 'right';
      if (margin <= this.range.high && margin >= this.range.low) {
        const y = this.y(margin);
        ctx.setLineDash([9, 7]);
        this.line(ctx, PAD.left, y, width - PAD.right, y, colour('--loss'), 2);
        ctx.setLineDash([]);
        ctx.fillText(`margin call at ${dollars(margin)}`, width - PAD.right, y + 10);
      } else {
        const up = margin > this.range.high;
        ctx.fillText(`margin call at ${dollars(margin)} ${up ? '↑' : '↓'}`, width - PAD.right,
          up ? PAD.top : height - PAD.bottom - 8);
      }
      ctx.textAlign = 'left';
    }

    // Labels that would land on the same spot are stacked instead.
    const used = new Map<string, number>();
    const stack = (x: number, y: number) => {
      const key = `${Math.round(x / 40)},${Math.round(y / 12)}`;
      const count = used.get(key) ?? 0;
      used.set(key, count + 1);
      return count * 13;
    };

    // Each open option: its strike, from the day it began to the day it expires.
    if (!this.samsSide) {
      for (const option of state.options) {
        const tone = option.call ? '#2f9e62' : '#d9555c';
        const y = this.y(option.strike);
        const from = this.x(option.opened);
        const to = this.x(option.expiry);
        ctx.setLineDash([3, 5]);
        this.line(ctx, from, y, to, y, tone, 2);
        ctx.setLineDash([]);
        this.line(ctx, to, y - 9, to, y + 9, tone, 3);
        ctx.fillStyle = tone;
        ctx.fillText(`${option.written ? 'sold ' : ''}${optionName(option)}`, from + 6, y - 9 - stack(from, y));
      }
    }

    // Each open future: the price it started at, from then to the day it ends.
    if (!this.samsSide) {
      for (const future of state.futures) {
        const y = this.y(future.entry);
        const from = this.x(future.opened);
        const to = this.x(future.expiry);
        ctx.setLineDash([12, 4, 2, 4]);
        this.line(ctx, from, y, to, y, colour('--future'), 2);
        ctx.setLineDash([]);
        this.line(ctx, to, y - 9, to, y + 9, colour('--future'), 3);
        ctx.fillStyle = colour('--future');
        const text = `${future.sold ? 'sold' : 'bought'} ${futureName(future.quantity)}`;
        ctx.fillText(text, from + 6, y + 10 + stack(from, y));
      }
    }

    for (let day = 1; day <= last; day++) {
      const up = state.prices[day] >= state.prices[day - 1];
      ctx.globalAlpha = day > state.day ? 0.35 : 1; // the future is faded
      this.line(ctx, this.x(day - 1), this.y(state.prices[day - 1]), this.x(day), this.y(state.prices[day]),
        up ? colour('--gain') : colour('--loss'), 3);
    }
    ctx.globalAlpha = 1;

    for (const event of state.events) {
      if (event.day > last) continue;
      const x = this.x(event.day);
      const y = this.y(state.prices[event.day]);
      if (event.type === 'deposit') {
        if (event.toSam !== this.samsSide) continue;
        this.dot(ctx, x, height - PAD.bottom + 8, 6, '#ffcb00');
      } else if (!event.applied) {
        this.dot(ctx, x, y, 6, '#9a9a9a');
      } else if (event.type === 'future' || event.type === 'closeFuture') {
        if (!this.samsSide) this.dot(ctx, x, y, 5, colour('--future'));
      } else if (event.type !== 'buy' && event.type !== 'sell') {
        if (!this.samsSide) this.dot(ctx, x, y, 5, event.call ? '#2f9e62' : '#d9555c');
      } else {
        const buy = (event.type === 'buy') !== this.samsSide;
        const side = buy ? 1 : -1; // buys point up from below, sales down from above
        ctx.fillStyle = buy ? colour('--gain') : colour('--loss');
        ctx.beginPath();
        ctx.moveTo(x, y + 6 * side);
        ctx.lineTo(x - 8, y + 19 * side);
        ctx.lineTo(x + 8, y + 19 * side);
        ctx.fill();
        if (event.quantity > 1) ctx.fillText(`×${event.quantity}`, x + 10, y + 15 * side);
      }
    }

    // Where options ran out: what they paid, on their last day.
    if (!this.samsSide) {
      for (const end of state.settlements) {
        if (end.day - 1 > last || (this.hideFuture && end.day > state.day)) continue;
        const ex = this.x(end.day - 1);
        const ey = this.y(state.prices[end.day - 1]);
        ctx.fillStyle = end.gain > 0 ? colour('--gain') : muted;
        ctx.beginPath();
        ctx.moveTo(ex, ey - 7);
        ctx.lineTo(ex + 7, ey);
        ctx.lineTo(ex, ey + 7);
        ctx.lineTo(ex - 7, ey);
        ctx.fill();
        const text = end.amount !== 0 ? signed(end.amount) : end.day > state.day ? 'expires' : 'expired';
        ctx.fillText(text, ex + 10, ey + 12 + stack(ex, ey));
      }
    }

    // Where futures ran out, and what they earned in all.
    if (!this.samsSide) {
      for (const end of state.futureEnds) {
        if (end.day > last) continue;
        const ex = this.x(end.day);
        const ey = this.y(state.prices[end.day]);
        ctx.fillStyle = colour('--future');
        ctx.beginPath();
        ctx.moveTo(ex, ey - 7);
        ctx.lineTo(ex + 7, ey);
        ctx.lineTo(ex, ey + 7);
        ctx.lineTo(ex - 7, ey);
        ctx.fill();
        const text = end.day > state.day ? 'ends' : signed(end.earned);
        ctx.fillText(text, ex + 10, ey + 12 + stack(ex, ey));
      }
    }

    // A red cross where the lender forced you out.
    for (const call of state.calls) {
      if (call.day > last) continue;
      const cx = this.x(call.day);
      const cy = this.y(state.prices[call.day]);
      this.line(ctx, cx - 7, cy - 7, cx + 7, cy + 7, colour('--loss'), 4);
      this.line(ctx, cx - 7, cy + 7, cx + 7, cy - 7, colour('--loss'), 4);
      ctx.fillStyle = colour('--loss');
      ctx.fillText('margin call', cx + 11, cy);
    }

    const x = this.x(state.day);
    this.line(ctx, x, PAD.top, x, height - PAD.bottom, muted, 2);
    this.dot(ctx, x, this.y(state.price), 7, ink);

    if (this.hover !== undefined && this.hover <= last) {
      const hx = this.x(this.hover);
      this.dot(ctx, hx, this.y(state.prices[this.hover]), 4, ink);
      ctx.fillStyle = ink;
      ctx.textAlign = 'center';
      ctx.fillText(dollars(state.prices[this.hover]), Math.min(width - 40, Math.max(80, hx)), height - 8);
      ctx.textAlign = 'left';
    }
  }

  private line(ctx: CanvasRenderingContext2D, x1: number, y1: number, x2: number, y2: number, color: string, width: number) {
    ctx.strokeStyle = color;
    ctx.lineWidth = width;
    ctx.lineCap = 'round';
    ctx.beginPath();
    ctx.moveTo(x1, y1);
    ctx.lineTo(x2, y2);
    ctx.stroke();
  }

  private dot(ctx: CanvasRenderingContext2D, x: number, y: number, radius: number, color: string) {
    ctx.fillStyle = color;
    ctx.beginPath();
    ctx.arc(x, y, radius, 0, Math.PI * 2);
    ctx.fill();
  }
}
