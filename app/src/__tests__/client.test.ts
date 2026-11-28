import { ApiError, DeviceClient, describeError, normalizeBaseUrl } from '@/api/client';

type FetchArgs = Parameters<typeof fetch>;

function mockFetch(status: number, body: unknown) {
  return jest.fn(async (..._args: FetchArgs) => ({
    ok: status >= 200 && status < 300,
    status,
    json: async () => body,
  })) as unknown as jest.MockedFunction<typeof fetch>;
}

describe('normalizeBaseUrl', () => {
  it('adds http:// and strips trailing slashes', () => {
    expect(normalizeBaseUrl('192.168.1.50')).toBe('http://192.168.1.50');
    expect(normalizeBaseUrl(' smartac-a1b2c3.local/ ')).toBe('http://smartac-a1b2c3.local');
    expect(normalizeBaseUrl('http://10.0.0.5:8080//')).toBe('http://10.0.0.5:8080');
  });
});

describe('DeviceClient', () => {
  it('sends the API key and JSON body', async () => {
    const f = mockFetch(200, { ok: true, code: 'poweron' });
    const c = new DeviceClient({ host: '10.0.0.5', apiKey: 'secretkey1', fetchImpl: f });
    await expect(c.sendIr('poweron')).resolves.toEqual({ ok: true, code: 'poweron' });

    const [url, init] = f.mock.calls[0];
    expect(url).toBe('http://10.0.0.5/api/v1/ir/send');
    expect(init?.method).toBe('POST');
    expect((init?.headers as Record<string, string>)['X-API-Key']).toBe('secretkey1');
    expect(init?.body).toBe(JSON.stringify({ code: 'poweron' }));
  });

  it('does not send the API key to /health', async () => {
    const f = mockFetch(200, { status: 'ok', version: '2.0.0', uptimeS: 1 });
    await new DeviceClient({ host: 'h', apiKey: 'secretkey1', fetchImpl: f }).health();
    expect((f.mock.calls[0][1]?.headers as Record<string, string>)['X-API-Key']).toBeUndefined();
  });

  it('maps 401 to an unauthorized error', async () => {
    const f = mockFetch(401, { error: { code: 'unauthorized', message: 'nope' } });
    const err = await new DeviceClient({ host: 'h', apiKey: 'x', fetchImpl: f })
      .status()
      .catch((e: unknown) => e);
    expect(err).toBeInstanceOf(ApiError);
    expect((err as ApiError).kind).toBe('unauthorized');
    expect(describeError(err)).toMatch(/API key/);
  });

  it('maps 404 and 422 with the device message', async () => {
    const f404 = mockFetch(404, { error: { code: 'unknown_code', message: 'not stored' } });
    await expect(
      new DeviceClient({ host: 'h', apiKey: 'x', fetchImpl: f404 }).sendIr('x'),
    ).rejects.toMatchObject({ kind: 'not_found', message: 'not stored', code: 'unknown_code' });

    const f422 = mockFetch(422, {
      error: { code: 'invalid_schedule', message: 'hour must be 0-23' },
    });
    await expect(
      new DeviceClient({ host: 'h', apiKey: 'x', fetchImpl: f422 }).putSchedules([]),
    ).rejects.toMatchObject({ kind: 'validation', status: 422 });
  });

  it('maps network failures', async () => {
    const f = jest.fn(async () => {
      throw new TypeError('Network request failed');
    }) as unknown as typeof fetch;
    await expect(
      new DeviceClient({ host: 'h', apiKey: 'x', fetchImpl: f }).status(),
    ).rejects.toMatchObject({ kind: 'network' });
  });
});
