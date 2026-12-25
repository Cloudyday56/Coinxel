// The C++ side of Coinxel, loaded as WebAssembly. These types describe the
// functions bound in src/web/main_web.cpp. All money is in whole cents.

export interface TradeEvent {
  id: number;
  day: number;
  type: 'buy' | 'sell' | 'deposit';
  quantity: number;
  price: number;
  gain: number; // your gain
  otherGain: number; // Sam's gain
  refusal: '' | 'cash' | 'shares' | 'margin'; // why it could not happen
  toSam: boolean; // for deposits
  applied: boolean;
  sharesAfter: number; // yours; negative when you owe shares
}

// The lender buying back everything you owe because the price rose too far.
export interface MarginCall {
  day: number;
  shares: number;
  price: number;
  gain: number;
}

export interface Account {
  cash: number;
  shares: number;
  averageCost: number;
  unrealized: number;
  realized: number;
  totalProfit: number;
  deposited: number;
  marginLine: number; // price that forces a buy-back; 0 when not short
}

export interface State {
  day: number;
  playing: boolean;
  speed: number;
  shape: number;
  yourCash: number;
  samCash: number;
  samShares: number;
  price: number;
  traders: [Account, Account]; // you, then Sam
  prices: number[];
  events: TradeEvent[];
  calls: MarginCall[];
}

export interface Engine {
  version(): number;
  dates(): string[];
  state(): State;
  buy(quantity: number): boolean;
  sell(quantity: number): boolean;
  deposit(toSam: boolean, thousands: number): void;
  setView(view: number): void;
  setDay(day: number): void;
  step(days: number): void;
  togglePlay(): void;
  undo(): void;
  removeEvent(id: number): void;
  reset(): void;
  newCurve(): void;
  setShape(shape: number): void;
  setSpeed(speed: number): void;
  setSettings(yourCash: number, samCash: number, samShares: number): void;
  load(settings: number[], prices: number[], events: number[]): boolean;
  beginDrag(): void;
  dragPrice(day: number, cents: number, radius: number): void;
  endDrag(): void;
  paint(fromDay: number, fromCents: number, toDay: number, toCents: number): void;
  setTheme(theme: number): void;
}

type Factory = (options: object) => Promise<Engine>;

declare global {
  interface Window {
    createCoinxel?: Factory;
  }
}

function loadScript(src: string): Promise<void> {
  return new Promise((resolve, reject) => {
    const script = document.createElement('script');
    script.src = src;
    script.onload = () => resolve();
    script.onerror = () => reject(new Error(`Could not load ${src}`));
    document.head.append(script);
  });
}

export async function loadEngine(canvas: HTMLCanvasElement): Promise<Engine> {
  // Make the canvas opaque. Otherwise see-through pixels (soft text edges) mix
  // with the page's blue background and the colors come out wrong.
  const getContext = canvas.getContext.bind(canvas) as (type: string, options?: object) => any;
  canvas.getContext = ((type: string, options?: object) =>
    getContext(type, { ...options, alpha: false })) as typeof canvas.getContext;
  canvas.addEventListener('contextmenu', (e) => e.preventDefault()); // right-drag orbits

  const folder = `${import.meta.env.BASE_URL}wasm/`;
  await loadScript(`${folder}coinxel.js`);
  return window.createCoinxel!({ canvas, locateFile: (file: string) => folder + file });
}
