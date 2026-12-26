// A shared world lives entirely in the link, after the #. No server stores it.
import type { Engine, State } from './engine';

interface Saved {
  v: 1 | 2;
  s: number[]; // your cash, Sam's cash, Sam's shares, jumpiness (version 2)
  p: number[]; // one price per day, in cents
  // Per event: day, kind, quantity, flags, and in version 2: strike, days, and
  // the position of the option a later action refers to.
  e: number[];
}

const KINDS = { buy: 0, sell: 1, deposit: 2, option: 3, close: 4, exercise: 5, future: 6, closeFuture: 7 } as const;
const PREFIX = '#world=';

export function shareLink(state: State): string {
  const saved: Saved = {
    v: 2,
    s: [state.yourCash, state.samCash, state.samShares, state.jumpiness],
    p: state.prices,
    e: state.events.flatMap((e) => {
      const flags = e.type === 'option' ? (e.call ? 1 : 0) + (e.written ? 2 : 0)
        : e.type === 'future' ? (e.sold ? 1 : 0)
        : e.toSam ? 1 : 0;
      const at = e.ref ? state.events.findIndex((other) => other.id === e.ref) : 0;
      return [e.day, KINDS[e.type], e.quantity, flags, e.strike ?? 0, e.days ?? 0, at];
    }),
  };
  const code = btoa(JSON.stringify(saved)).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
  return `${location.origin}${location.pathname}${PREFIX}${code}`;
}

/** Loads the world in the address bar, if any. Returns false if it is damaged. */
export function openLink(engine: Engine): boolean {
  if (!location.hash.startsWith(PREFIX)) return true;
  // Anyone can write a link, so check the shape here; C++ checks every value.
  try {
    const code = location.hash.slice(PREFIX.length).replace(/-/g, '+').replace(/_/g, '/');
    if (code.length > 20_000) return false;
    const saved = JSON.parse(atob(code)) as Saved;
    const numbers = (list: unknown) => Array.isArray(list) && list.every((n) => typeof n === 'number');
    if ((saved.v !== 1 && saved.v !== 2) || !numbers(saved.s) || !numbers(saved.p) || !numbers(saved.e)) {
      return false;
    }
    if (saved.v === 1) {
      // Links from before options: add the normal jumpiness and three empty fields.
      const events: number[] = [];
      for (let i = 0; i + 3 < saved.e.length; i += 4) events.push(...saved.e.slice(i, i + 4), 0, 0, 0);
      return engine.load([...saved.s, 2], saved.p, events);
    }
    return engine.load(saved.s, saved.p, saved.e);
  } catch {
    return false;
  }
}
