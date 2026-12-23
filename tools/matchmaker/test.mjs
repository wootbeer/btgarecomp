// Checks worker.js without Cloudflare or a network:
//
//   node tools/matchmaker/test.mjs [another worker.js]
//
// The Durable Objects (GAMES, LOBBIES) are the Worker's own classes over
// in-memory storage, and Date.now() is a clock the tests move.
import { readFileSync } from "node:fs";
import assert from "node:assert/strict";

const file = process.argv[2] || new URL("worker.js", import.meta.url);
const { default: worker, Game, Directory } =
  await import("data:text/javascript;base64," + readFileSync(file).toString("base64"));

globalThis.fetch = () => { throw new Error("the tests don't use the network"); };
let now = 1_800_000_000_000;
Date.now = () => now;

class Storage {
  map = new Map();
  async get(key) { return structuredClone(this.map.get(key)); }
  async put(key, value) { this.map.set(key, structuredClone(value)); }
  async delete(key) { return this.map.delete(key); }
  async deleteAll() { this.map.clear(); }
  async setAlarm() {}
  async list({ prefix = "" } = {}) {
    return new Map([...this.map].filter(([key]) => key.startsWith(prefix)));
  }
}

function namespace(Class, env) {
  const objects = new Map();
  return {
    idFromName: (name) => name,
    get(id) {
      if (!objects.has(id)) objects.set(id, new Class({ storage: new Storage() }, env));
      return { fetch: (url) => objects.get(id).fetch(new Request(url)) };
    },
  };
}

// A fresh Worker, with nothing hosted or listed.
function server() {
  const env = {};
  env.GAMES = namespace(Game, env);
  env.LOBBIES = namespace(Directory, env);
  return async (ip, route, params = {}) => {
    const url = "https://match.test" + route + "?" + new URLSearchParams(params);
    const answer = await worker.fetch(new Request(url, { headers: { "cf-connecting-ip": ip } }), env);
    return { status: answer.status, body: await answer.text() };
  };
}

const V = "build1";
const HOST4 = "203.0.113.5", JOIN4 = "198.51.100.7";
const HOST6 = "2001:db8:1:1::5", JOIN6 = "2001:db8:2:2::7";
const NONE = { addr: "-", local: "-", v: V };

async function host(call, ip, params = {}) {
  const { status, body } = await call(ip, "/host", { ...NONE, ...params });
  assert.equal(status, 200, body);
  const [code, token] = body.split(" ");
  return { code, token };
}

async function listed(call, v = V) {
  const { body } = await call(HOST4, "/list", { v });
  return body ? body.split("\n") : [];
}

async function listedFrom(ips) {
  const call = server();
  for (const ip of ips) await host(call, ip, { public: "1" });
  return (await listed(call)).length;
}

const tests = {
  async "host, list, poll, join and close"() {
    const call = server();
    const { code, token } = await host(call, HOST4,
      { addr: HOST4 + ":40000", local: "192.168.1.5:5000", public: "1", name: "My <game>" });
    assert.deepEqual(await listed(call), [code + "\t1\tMy game"]);
    assert.deepEqual(await listed(call, "build2"), []);
    assert.equal((await call(HOST4, "/poll", { code, token })).body, "waiting");

    const joined = await call(JOIN4, "/join", { code, addr: JOIN4 + ":41000", local: "10.0.0.7:6000", v: V });
    assert.deepEqual(joined, { status: 200, body: `${HOST4}:40000 192.168.1.5:5000 ${HOST4}:5000` });
    assert.equal((await call(HOST4, "/poll", { code, token, players: "2" })).body,
      `${JOIN4}:41000 10.0.0.7:6000 ${JOIN4}:6000`);
    assert.deepEqual(await listed(call), [code + "\t2\tMy game"]);

    assert.deepEqual(await call(HOST4, "/close", { code, token }), { status: 200, body: "closed" });
    assert.deepEqual(await listed(call), []);
    assert.equal((await call(JOIN4, "/join", { code, ...NONE })).status, 404);
  },

  async "a wrong token gets 404"() {
    const call = server();
    const { code, token } = await host(call, HOST4);
    assert.equal((await call(HOST4, "/poll", { code, token: "WRONG" })).status, 404);
    assert.equal((await call(HOST4, "/close", { code, token: "WRONG" })).status, 404);
    assert.equal((await call(HOST4, "/poll", { code, token })).status, 200);
  },

  async "another build gets 409 with the host's version"() {
    const call = server();
    const { code } = await host(call, HOST4, { vn: "0.1.13" });
    assert.deepEqual(await call(JOIN4, "/join", { code, ...NONE, v: "build2" }), { status: 409, body: "version 0.1.13" });
  },

  async "a fifth player gets 409 full"() {
    const call = server();
    const { code } = await host(call, HOST4);
    const join = (n) => call("198.51.100." + n, "/join", { code, ...NONE, addr: `198.51.100.${n}:40000` });
    for (const n of [1, 2, 3]) assert.equal((await join(n)).status, 200);
    assert.deepEqual(await join(4), { status: 409, body: "full" });
    assert.equal((await join(2)).status, 200); // already in
  },

  async "over IPv4, an address that isn't the caller's is dropped"() {
    const call = server();
    const { code, token } = await host(call, HOST4, { addr: "5.5.5.5:40000" });
    assert.equal((await call(JOIN4, "/join", { code, ...NONE, addr: "6.6.6.6:40000" })).body, "- - -");
    assert.equal((await call(HOST4, "/poll", { code, token })).body, "- - -");
  },

  async "5 public games from one IPv4 address: 3 listed"() {
    assert.equal(await listedFrom(Array(5).fill(HOST4)), 3);
  },

  async "8 public games from 8 IPv6 networks: 8 listed"() {
    assert.equal(await listedFrom([1, 2, 3, 4, 5, 6, 7, 8].map((n) => `2001:db8:0:${n}::1`)), 8);
  },

  async "8 public games from one IPv6 network: 3 listed"() {
    // One /64, its devices and ways of writing it.
    assert.equal(await listedFrom([
      "2001:db8:0:1::1", "2001:db8:0:1::2", "2001:db8::1:0:0:0:3", "2001:DB8:0:1::4",
      "2001:0db8:0000:0001:0000:0000:0000:0005", "2001:db8:0:1:aaaa:bbbb:cccc:dddd",
      "2001:db8:0:1:a::", "2001:db8:0:1:1:2:3:4",
    ]), 3);
  },

  async "an address can list again after 10 minutes"() {
    for (const ip of [HOST4, HOST6]) {
      const call = server();
      for (let i = 0; i < 4; i++) await host(call, ip, { public: "1" });
      assert.equal((await listed(call)).length, 3);
      now += 9 * 60 * 1000; // the listings are gone, the limit isn't
      await host(call, ip, { public: "1" });
      assert.equal((await listed(call)).length, 0);
      now += 60 * 1000;
      await host(call, ip, { public: "1" });
      assert.equal((await listed(call)).length, 1);
    }
  },

  async "over IPv6, only an address a player could have is passed on"() {
    const cases = {
      "5.5.5.5:40000": "5.5.5.5:40000",
      "5.5.5.5:53": "-",
      "127.0.0.1:40000": "-",
      "10.0.0.1:40000": "-",
      "169.254.1.1:40000": "-",
      "224.0.0.1:40000": "-",
      "0.0.0.0:40000": "-",
    };
    const got = {};
    for (const addr of Object.keys(cases)) {
      const call = server();
      const { code, token } = await host(call, HOST6, { addr });
      const toJoiner = (await call(JOIN6, "/join", { code, ...NONE, addr })).body.split(" ")[0];
      const toHost = (await call(HOST6, "/poll", { code, token })).body.split(" ")[0];
      assert.equal(toHost, toJoiner);
      got[addr] = toJoiner;
    }
    assert.deepEqual(got, cases);
  },
};

let failed = 0;
for (const [name, test] of Object.entries(tests)) {
  try {
    await test();
    console.log("ok    " + name);
  } catch (error) {
    failed++;
    console.log("FAIL  " + name + "\n      " + error.message.replace(/\n/g, "\n      "));
  }
}
console.log(failed ? `${failed} of ${Object.keys(tests).length} failed` : "all passed");
process.exitCode = failed ? 1 : 0;
