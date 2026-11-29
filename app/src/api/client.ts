import type { AutoConfig, DeviceEvent, DeviceStatus, Health, Schedule } from './types';

export type ApiErrorKind =
  | 'network' // device unreachable / timeout
  | 'unauthorized' // wrong API key
  | 'not_found'
  | 'validation'
  | 'server';

export class ApiError extends Error {
  constructor(
    public readonly kind: ApiErrorKind,
    message: string,
    public readonly status?: number,
    public readonly code?: string,
  ) {
    super(message);
    this.name = 'ApiError';
  }
}

export interface ClientOptions {
  host: string; // "192.168.1.50", "192.168.1.50:80" or "smartac-a1b2c3.local"
  apiKey: string;
  timeoutMs?: number;
  fetchImpl?: typeof fetch;
}

export function normalizeBaseUrl(host: string): string {
  const trimmed = host.trim().replace(/\/+$/, '');
  return /^https?:\/\//i.test(trimmed) ? trimmed : `http://${trimmed}`;
}

/** Typed client for the Smart AC firmware REST API v1. */
export class DeviceClient {
  private readonly baseUrl: string;
  private readonly apiKey: string;
  private readonly timeoutMs: number;
  private readonly fetchImpl: typeof fetch;

  constructor(opts: ClientOptions) {
    this.baseUrl = `${normalizeBaseUrl(opts.host)}/api/v1`;
    this.apiKey = opts.apiKey;
    this.timeoutMs = opts.timeoutMs ?? 5000;
    // Wrap the global fetch: calling it detached (this.fetchImpl(...)) throws
    // "Illegal invocation" in browsers.
    this.fetchImpl = opts.fetchImpl ?? ((input, init) => fetch(input, init));
  }

  health() {
    return this.request<Health>('GET', '/health', undefined, false);
  }
  status() {
    return this.request<DeviceStatus>('GET', '/status');
  }
  sendIr(code: string) {
    return this.request<{ ok: true; code: string }>('POST', '/ir/send', { code });
  }
  listCodes() {
    return this.request<{ codes: string[] }>('GET', '/ir/codes');
  }
  getAuto() {
    return this.request<AutoConfig>('GET', '/auto');
  }
  updateAuto(patch: Partial<Pick<AutoConfig, 'enabled' | 'threshold' | 'hysteresis' | 'target'>>) {
    return this.request<AutoConfig>('PUT', '/auto', patch);
  }
  getSchedules() {
    return this.request<Schedule[]>('GET', '/schedules');
  }
  putSchedules(list: Schedule[]) {
    return this.request<Schedule[]>('PUT', '/schedules', list);
  }
  events() {
    return this.request<DeviceEvent[]>('GET', '/events');
  }
  reboot() {
    return this.request<{ ok: true }>('POST', '/system/reboot');
  }

  private async request<T>(
    method: 'GET' | 'POST' | 'PUT',
    path: string,
    body?: unknown,
    auth = true,
  ): Promise<T> {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), this.timeoutMs);
    const headers: Record<string, string> = { Accept: 'application/json' };
    if (auth) headers['X-API-Key'] = this.apiKey;
    if (body !== undefined) headers['Content-Type'] = 'application/json';

    let res: Response;
    try {
      res = await this.fetchImpl(`${this.baseUrl}${path}`, {
        method,
        headers,
        body: body === undefined ? undefined : JSON.stringify(body),
        signal: controller.signal,
      });
    } catch {
      throw new ApiError('network', 'Device not reachable. Check the address and Wi-Fi.');
    } finally {
      clearTimeout(timer);
    }

    let data: unknown = null;
    try {
      data = await res.json();
    } catch {
      // empty or non-JSON body
    }

    if (res.ok) return data as T;

    const err = (data as { error?: { code?: string; message?: string } } | null)?.error;
    const message = err?.message ?? `Request failed (${res.status})`;
    const kind: ApiErrorKind =
      res.status === 401
        ? 'unauthorized'
        : res.status === 404
          ? 'not_found'
          : res.status === 400 || res.status === 422
            ? 'validation'
            : 'server';
    throw new ApiError(kind, message, res.status, err?.code);
  }
}

export function describeError(e: unknown): string {
  if (e instanceof ApiError) {
    if (e.kind === 'unauthorized') return 'Wrong API key. Check it in device settings.';
    return e.message;
  }
  return 'Something went wrong.';
}
