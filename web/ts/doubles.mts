// SPDX-License-Identifier: BSD-3-Clause
/**
 * The page's side of the engine's doubles (web/src/double.h): every object
 * the interface makes that isn't really there. C++ calls `owlDoubles`, a
 * global, with JSON; what each kind answers is in app/.
 */

export type Json =
  | null
  | boolean
  | number
  | string
  | readonly Json[]
  | { readonly [name: string]: Json };

export type Values = Record<string, Json>;

/** One object of the interface's. */
export class Double {
  readonly values: Values = {};
  readonly number: number;
  readonly kind: string;
  readonly parent: Double | undefined;
  /** Its name in its parent: a property's, or the one a call gave. */
  readonly role: string;

  constructor(number: number, kind: string, parent: Double | undefined, role: string) {
    this.number = number;
    this.kind = kind;
    this.parent = parent;
    this.role = role;
  }

  text(name: string): string {
    return String(this.values[name] ?? '');
  }

  count(name: string): number {
    return Number(this.values[name] ?? 0);
  }

  /** Sets a property in the interface; "rows" is a list's rows. */
  set(name: string, value: Json): void {
    this.values[name] = value;
    engine().put(saying(this.number, name, value));
  }

  /** Emits one of its signals. */
  tell(signal: string, ...args: readonly Json[]): void {
    engine().tell(saying(this.number, signal, args));
  }

  /** The object a property points to, made if it wasn't yet. */
  at(property: string): Double | undefined {
    return find(engine().look(saying(this.number, property)));
  }
}

export interface Kind {
  /** Its values as it is made. */
  readonly first?: (self: Double) => Values;
  /** Its functions' answers, by name. */
  readonly calls?: Readonly<
    Record<string, (self: Double, args: readonly Json[]) => Json | void>
  >;
  /** What to do when the interface sets a property. */
  readonly wrote?: Readonly<Record<string, (self: Double, value: Json) => void>>;
}

/** The engine's functions, each for an object; the rest is in `pending`. */
interface Engine {
  put(number: number): void;
  tell(number: number): void;
  look(number: number): number;
}

/** What goes with the call being made: C++ asks for it first thing (`said`). */
let pending = '[]';

function saying(number: number, name: string, value: Json = null): number {
  pending = JSON.stringify([name, value]);
  return number;
}

const live = new Map<number, Double>();
let running: Engine | undefined;

function engine(): Engine {
  if (running === undefined) throw new Error('the engine is not running');
  return running;
}

export function find(number: number): Double | undefined {
  return live.get(number);
}

/** Every object of a kind, the oldest first. */
export function all(kind: string): Double[] {
  return [...live.values()].filter((one) => one.kind === kind);
}

/** What C++ calls: text in, text out, a value always inside a list. */
export function owlDoubles(kinds: Readonly<Record<string, Kind>>, shown: () => void) {
  const guarded = <T,>(what: string, run: () => T): T | undefined => {
    try {
      return run();
    } catch (error) {
      console.error(`shell: ${what}:`, error);
      return undefined;
    }
  };
  const answer = (value: Json | void | undefined): string | undefined =>
    value === undefined ? undefined : JSON.stringify([value]);
  const held = (json: string): Json => (JSON.parse(json) as readonly Json[])[0] ?? null;

  return {
    start(put: Engine['put'], tell: Engine['tell'], look: Engine['look']): void {
      running = { put, tell, look };
    },
    said: (): string => pending,
    made(number: number, kind: string, parent: number, role: string): string | undefined {
      const self = new Double(number, kind, live.get(parent), role);
      live.set(number, self);
      const first = guarded(`${kind} is made`, () => kinds[kind]?.first?.(self));
      if (first !== undefined) Object.assign(self.values, first);
      return answer(first);
    },
    ask(number: number, name: string, json: string): string | undefined {
      const self = live.get(number);
      const call = self && kinds[self.kind]?.calls?.[name];
      if (self === undefined || call === undefined) return undefined;
      const args = held(json);
      return answer(
        guarded(`${self.kind}.${name}`, () => call(self, Array.isArray(args) ? args : [])),
      );
    },
    wrote(number: number, name: string, json: string): void {
      const self = live.get(number);
      if (self === undefined) return;
      const value = held(json);
      self.values[name] = value;
      guarded(`${self.kind}.${name} is set`, () => kinds[self.kind]?.wrote?.[name]?.(self, value));
    },
    gone(number: number): void {
      live.delete(number);
    },
    shown,
  };
}
