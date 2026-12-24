// The price curve. Dragging the line reshapes it; dragging elsewhere moves through time.
import type { Engine, State } from './engine';
import { dollars } from './format';

const PAD = { left: 56, right: 12, top: 14, bottom: 24 };
const GRAB_DISTANCE = 14; // pixels from the line that count as grabbing it
const DRAG_START = 4; // pixels of movement before a press becomes a reshape

type Gesture =
  | { kind: 'none' }
  | { kind: 'scrub' }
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

  private down(e: PointerEvent) {
    if (!this.state || e.button !== 0) return;
    this.canvas.setPointerCapture(e.pointerId);
    if (this.onLine(e.offsetX, e.offsetY)) {
      this.gesture = { kind: 'grab', day: this.dayAt(e.offsetX), startY: e.offsetY, reshaping: false };
    } else {
      this.gesture = { kind: 'scrub' };
      this.engine.setDay(this.dayAt(e.offsetX));
    }
  }

  private move(e: PointerEvent) {
    if (!this.state) return;
    const g = this.gesture;
    if (g.kind === 'scrub') {
      this.engine.setDay(this.dayAt(e.offsetX));
    } else if (g.kind === 'grab') {
      if (!g.reshaping && Math.abs(e.offsetY - g.startY) < DRAG_START) return;
      if (!g.reshaping) {
        g.reshaping = true;
        this.engine.beginDrag();
      }
      this.engine.dragPrice(g.day, this.centsAt(e.offsetY), this.radius());
    } else {
      this.hover = this.dayAt(e.offsetX);
      this.canvas.style.cursor = this.onLine(e.offsetX, e.offsetY) ? 'ns-resize' : 'ew-resize';
      this.draw();
    }
  }

  private up() {
    const g = this.gesture;
    this.gesture = { kind: 'none' };
    if (g.kind !== 'grab') return;
    if (g.reshaping) {
      this.engine.endDrag();
      this.draw(); // fit the scale to the new curve
    } else {
      this.engine.setDay(g.day); // a click on the line, not a drag
    }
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

    const last = this.lastShown(state);
    // Keep the scale still while reshaping, so the line stays under the pointer.
    if (!(this.gesture.kind === 'grab' && this.gesture.reshaping)) {
      const shown = state.prices.slice(0, last + 1);
      const low = Math.min(...shown);
      const high = Math.max(...shown);
      const room = Math.max(1000, (high - low) * 0.35);
      this.range = { low: Math.max(0, low - room), high: high + room };
    }

    ctx.font = "12px 'Sniglet', sans-serif";
    ctx.textBaseline = 'middle';
    for (let i = 0; i <= 3; i++) {
      const cents = this.range.low + ((this.range.high - this.range.low) * i) / 3;
      const y = this.y(cents);
      this.line(ctx, PAD.left, y, width - PAD.right, y, '#ebe6f2', 1);
      ctx.fillStyle = '#8d86a3';
      ctx.fillText(`$${Math.round(cents / 100)}`, 8, y);
    }

    const me = state.traders[this.samsSide ? 1 : 0];
    if (me.shares > 0) {
      const y = this.y(me.averageCost);
      this.line(ctx, PAD.left, y, width - PAD.right, y, '#ffa100', 2);
      ctx.fillStyle = '#d98900';
      ctx.fillText(this.samsSide ? "Sam's average" : 'your average', width - PAD.right - 80, y - 9);
    }

    for (let day = 1; day <= last; day++) {
      const up = state.prices[day] >= state.prices[day - 1];
      ctx.globalAlpha = day > state.day ? 0.35 : 1; // the future is faded
      this.line(ctx, this.x(day - 1), this.y(state.prices[day - 1]), this.x(day), this.y(state.prices[day]),
        up ? '#00752c' : '#be2137', 3);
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
      } else {
        const buy = (event.type === 'buy') !== this.samsSide;
        const side = buy ? 1 : -1; // buys point up from below, sales down from above
        ctx.fillStyle = buy ? '#00752c' : '#e62937';
        ctx.beginPath();
        ctx.moveTo(x, y + 6 * side);
        ctx.lineTo(x - 8, y + 19 * side);
        ctx.lineTo(x + 8, y + 19 * side);
        ctx.fill();
        if (event.quantity > 1) ctx.fillText(`×${event.quantity}`, x + 10, y + 15 * side);
      }
    }

    const x = this.x(state.day);
    this.line(ctx, x, PAD.top, x, height - PAD.bottom, 'rgba(62,52,90,0.5)', 2);
    this.dot(ctx, x, this.y(state.price), 7, '#3e345a');

    if (this.hover !== undefined && this.hover <= last) {
      const hx = this.x(this.hover);
      this.dot(ctx, hx, this.y(state.prices[this.hover]), 4, '#3e345a');
      ctx.fillStyle = '#3e345a';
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
