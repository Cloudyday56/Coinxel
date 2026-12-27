// The C++ side of Coinxel, loaded as WebAssembly. These types describe the
// functions bound in src/web/main_web.cpp. All money is in whole cents.

export interface TradeEvent {
  id: number;
  day: number;
  type: 'buy' | 'sell' | 'deposit' | 'option' | 'close' | 'exercise' | 'future' | 'closeFuture';
  quantity: number;
  price: number;
  gain: number; // your gain
  otherGain: number; // Sam's gain
  refusal: '' | 'cash' | 'shares' | 'margin' | 'late' | 'gone' | 'worthless' | 'reserved'; // why it could not happen
  amount: number; // what an option action paid you; for 'closeFuture', what it earned in all
  ref: number; // for 'close', 'exercise' and 'closeFuture': the id of the event that opened it
  sold?: boolean; // for futures: sold, so it gains when the price falls
  call?: boolean; // these four are set for anything about an option
  written?: boolean;
  strike?: number;
  days?: number;
  toSam: boolean; // for deposits
  applied: boolean;
  sharesAfter: number; // yours; negative when you owe shares
}

// Everything you owe being closed by force: borrowed shares and sold options.
export interface MarginCall {
  day: number;
  shares: number;
  options: number;
  futures: number;
  price: number;
  cost: number;
  gain: number;
}

export interface OptionHolding {
  id: number;
  call: boolean;
  written: boolean;
  strike: number;
  opened: number;
  expiry: number; // the last day it can be used
  quantity: number;
  paid: number; // premium paid, or received if written
  value: number; // what it is worth today
  payout: number; // what using it today would pay
}

// An option that reached the end. `day` is the first day it is gone.
export interface Settlement {
  day: number;
  call: boolean;
  written: boolean;
  strike: number;
  quantity: number;
  price: number;
  amount: number;
  gain: number;
}

export interface FutureHolding {
  id: number;
  sold: boolean;
  quantity: number;
  opened: number;
  expiry: number; // the day it ends
  entry: number; // the price when opened
  earned: number; // paid to you so far (negative: by you)
}

// Futures that reach their last day.
export interface FutureEnd {
  day: number;
  sold: boolean;
  quantity: number;
  earned: number;
}

export interface FutureQuote {
  expiry: number;
  controls: number; // the value of the shares covered
  deposit: number; // the cash set aside
  refusal: string;
}

export interface Quote {
  premium: number;
  expiry: number;
  refusal: string;
}

export interface Account {
  cash: number;
  shares: number;
  averageCost: number;
  unrealized: number;
  realized: number;
  totalProfit: number;
  deposited: number;
  optionValue: number; // options you own minus those you sold
  marginAbove: number; // a price this high forces a buy-back; 0 if none
  marginBelow: number; // or this low
  setAside: number; // cash held as the futures deposit
  futuresToday: number; // today's futures payment
}

export interface State {
  day: number;
  playing: boolean;
  speed: number;
  shape: number;
  yourCash: number;
  samCash: number;
  samShares: number;
  jumpiness: number;
  price: number;
  traders: [Account, Account]; // you, then Sam
  prices: number[];
  events: TradeEvent[];
  calls: MarginCall[];
  options: OptionHolding[];
  settlements: Settlement[];
  futures: FutureHolding[];
  futureEnds: FutureEnd[];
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
  setSettings(yourCash: number, samCash: number, samShares: number, jumpiness: number): void;
  checkTrade(isSell: boolean, quantity: number): string; // '' if it would work
  quote(call: boolean, written: boolean, strike: number, days: number, quantity: number): Quote | null;
  openOption(call: boolean, written: boolean, strike: number, days: number, quantity: number): boolean;
  closeOption(id: number): boolean;
  exercise(id: number): boolean;
  quoteFuture(sold: boolean, days: number, quantity: number): FutureQuote | null;
  openFuture(sold: boolean, days: number, quantity: number): boolean;
  closeFuture(id: number): boolean;
  load(settings: number[], prices: number[], events: number[]): boolean;
  beginDrag(): void;
  dragPrice(day: number, cents: number, radius: number): void;
  endDrag(): void;
  paint(fromDay: number, fromCents: number, toDay: number, toCents: number): void;
  setTheme(theme: number): void;
  stallAt(x: number, y: number): 'options' | 'futures' | '';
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
  // A drag that leaves the 3D world still ends there. Without this, letting go
  // over a panel is missed and the world keeps turning.
  canvas.addEventListener('pointerdown', (e) => canvas.setPointerCapture(e.pointerId));

  const folder = `${import.meta.env.BASE_URL}wasm/`;
  await loadScript(`${folder}coinxel.js`);
  return window.createCoinxel!({ canvas, locateFile: (file: string) => folder + file });
}
