import assert from "node:assert/strict";
import {WeatherForecast, forecastDays, forecastTemperature} from "../custom_components/habbit_desk_pro/frontend/weather-preview.js";
const tick = () => new Promise(setImmediate);
let now = 0, changed = 0;
const requests = [];
const cache = new WeatherForecast((entity) => new Promise((resolve, reject) => requests.push({entity, resolve, reject})), () => changed++, () => now);
assert.equal(cache.read("", true).status, "unconfigured");
cache.read("weather.first", false); await tick(); assert.equal(requests.length, 0);
assert.equal(cache.read("weather.first").status, "loading");
cache.read("weather.first"); await tick(); assert.equal(requests.length, 1);
cache.read("weather.second"); await tick(); assert.equal(requests.length, 2);
requests[0].resolve({entity_id:"weather.first", forecast:[{temperature:5}]}); await tick(); assert.equal(changed, 0);
requests[1].resolve({entity_id:"weather.second", forecast:[{temperature:20}]}); await tick(); assert.equal(changed, 1);
assert.equal(cache.read("weather.second").forecast[0].temperature, 20);
now = 300001; assert.equal(cache.read("weather.second").status, "loading"); await tick();
requests[2].reject(Error("No daily forecast")); await tick();
assert.equal(cache.read("weather.second").status, "error");
now += 59000; cache.read("weather.second"); await tick(); assert.equal(requests.length, 3);
now += 1001; cache.read("weather.second"); await tick(); assert.equal(requests.length, 4);
cache.dispose(); requests[3].resolve({entity_id:"weather.second", forecast:[]}); await tick(); assert.equal(changed, 2);

const entries = [{datetime:"invalid"}, {datetime:"2026-12-01T12:00:00Z"},
  ...Array.from({length:10}, (_, i) => ({datetime:`2026-12-${String(i+2).padStart(2,"0")}T12:00:00Z`,temperature:i})).reverse(),
  {datetime:"2026-12-02T18:00:00Z",temperature:100}];
const days = forecastDays(entries, "Europe/Madrid", Date.parse("2026-12-02T00:30:00+01:00"));
assert.equal(days.length, 7); assert.equal(days[0].day, "2026-12-02"); assert.equal(days[0].temperature, 0);
assert.equal(days[6].day, "2026-12-08"); assert.equal(days[0].today, true);
assert.equal(forecastDays([{datetime:"2026-12-02"}], "Pacific/Kiritimati", Date.parse("2026-12-01T11:00:00Z"))[0].labelZone, "UTC");
assert.equal(forecastDays([{datetime:"2026-12-01T23:30:00Z"}], "Europe/Madrid", Date.parse("2026-12-02T00:00:00Z"))[0].day, "2026-12-02");
assert.equal(forecastTemperature(68, "°F", "celsius"), "20 °C");
assert.equal(forecastTemperature(293.15, "K", "fahrenheit"), "68 °F");
assert.equal(forecastTemperature(-1.5, "°C", "celsius"), "-2 °C");
assert.equal(forecastTemperature(null, "°C", "celsius"), "-- °C");
assert.equal(forecastTemperature(20, undefined, "celsius"), "-- °C");
console.log("PASS forecast cache, stale responses, refresh, failures, seven days, timezones and units");
