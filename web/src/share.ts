// A shared world lives entirely in the link, after the #. No server stores it.
import type { Engine, State } from './engine';

interface Saved {
  v: 1;
  s: number[]; // your cash, Sam's cash, Sam's shares
  p: number[]; // one price per day, in cents
  e: number[]; // four numbers per event: day, kind, quantity, to Sam
}

const KINDS = { buy: 0, sell: 1, deposit: 2 } as const;
const PREFIX = '#world=';

export function shareLink(state: State): string {
  const saved: Saved = {
    v: 1,
    s: [state.yourCash, state.samCash, state.samShares],
    p: state.prices,
    e: state.events.flatMap((e) => [e.day, KINDS[e.type], e.quantity, e.toSam ? 1 : 0]),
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
    if (saved.v !== 1 || !numbers(saved.s) || !numbers(saved.p) || !numbers(saved.e)) return false;
    return engine.load(saved.s, saved.p, saved.e);
  } catch {
    return false;
  }
}
