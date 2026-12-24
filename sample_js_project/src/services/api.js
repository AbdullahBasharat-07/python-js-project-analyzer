import { cacheGet, cacheSet } from './cache.js';
import { unusedImport } from '../utils/format.js';

/** Talks to the shop server. */
export class ApiClient {
  constructor(baseUrl) {
    this.baseUrl = baseUrl;
  }

  /** Lists the items (cached). */
  async list() {
    const hit = cacheGet('items');
    if (hit) return hit;
    const res = await fetch(this.baseUrl + '/items');
    const data = await res.json();
    cacheSet('items', data);
    return data;
  }

  neverCalledMethod() {
    return this.baseUrl;
  }
}

export function reset() {
  return null;
}
