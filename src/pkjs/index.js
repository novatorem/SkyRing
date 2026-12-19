// Phone side: fetches the weather (Open-Meteo, no key needed) when the watch asks, and picks the picture.
// Night-only and unreachable weather scenes have been pruned (34 active scenes, numbered 00..33).
var UNIT = 'celsius';

// Open-Meteo weather code -> remapped daytime picture ID in resources/data/art00..33.bin
var MAP = {
  0: 0, 1: 0, 2: 1, 3: 2,
  45: 25, 48: 20,
  51: 3, 53: 3, 55: 5, 56: 22, 57: 22,
  61: 3, 63: 5, 65: 6, 66: 22, 67: 22,
  71: 13, 73: 14, 75: 15, 77: 13,
  80: 4, 81: 5, 82: 6, 85: 13, 86: 17,
  95: 8, 96: 21, 99: 21
};

function num(v, fallback) {
  return (v === null || v === undefined || isNaN(v)) ? fallback : v;
}

function pickArt(r) {
  var d = r.daily || {};
  var code = num((d.weather_code || [])[0], 3);
  var tmax = num((d.temperature_2m_max || [])[0], 0);
  var tmin = num((d.temperature_2m_min || [])[0], 0);
  var gust = num((d.wind_gusts_10m_max || [])[0], 0);
  var mm = num((d.precipitation_sum || [])[0], 0);
  var curCode = r.current ? num(r.current.weather_code, code) : code;
  var rain = [51,53,55,61,63,65,80,81,82].indexOf(code) >= 0;
  var snow = (code >= 71 && code <= 77) || code === 85 || code === 86;
  var calm = code <= 3;
  var a = MAP[code] !== undefined ? MAP[code] : 2;
  if (rain && mm >= 50) a = 33;                                             // flash flood
  else if (rain && mm >= 30) a = 7;                                         // flooding rain
  else if (gust >= 118 && (rain || code >= 95)) a = 12;                     // hurricane-force wind
  else if (gust >= 90 && (rain || code >= 95)) a = 11;                      // tropical storm
  else if (gust >= 62 && calm) a = 9;                                       // gale
  else if (snow && gust >= 60) a = 17;                                      // snow squall
  else if (snow && gust >= 45) a = 16;                                      // blowing snow
  else if (snow && gust >= 35) a = 18;                                      // drifting snow
  else if (rain && gust >= 55) a = 10;                                      // rain squall
  else if ((rain && tmin <= 0 && tmax >= 0) || (snow && tmax >= 2)) a = 23; // wintry mix
  else if (calm && tmax >= 40) a = 32;                                      // extreme heat
  else if (calm && tmax >= 35) a = 26;                                      // scorching
  else if (calm && tmax <= -15) a = 24;                                     // deep freeze
  else if (code <= 1 && tmax <= -3) a = 19;                                 // frosty, clear winter day
  else if ([80,81,82].indexOf(code) >= 0 && curCode <= 2) a = code === 82 ? 31 : 30; // rainbow after showers
  return a;
}

function minutes(unix) {   // minutes since local midnight
  var d = new Date(unix * 1000);
  return d.getHours() * 60 + d.getMinutes();
}

function update() {
  navigator.geolocation.getCurrentPosition(function (pos) {
    var xhr = new XMLHttpRequest();
    xhr.timeout = 10000;
    xhr.onload = function () {
      try {
        var r = JSON.parse(xhr.responseText), art = pickArt(r);
        var rawWind = (r.hourly && r.hourly.wind_speed_10m) || [];
        var wind = rawWind.filter(function (v) { return typeof v === 'number' && !isNaN(v); });
        var curWind = num(r.current.wind_speed_10m, 0);
        var wlo = wind.length ? Math.min.apply(null, wind) : curWind;
        var whi = wind.length ? Math.max.apply(null, wind) : curWind;
        Pebble.sendAppMessage({
          TEMP: Math.round(num(r.current.apparent_temperature, 0)),
          REAL: Math.round(num(r.current.temperature_2m, 0)),
          LO: Math.round(num(r.daily.temperature_2m_min[0], 0)),
          HI: Math.round(num(r.daily.temperature_2m_max[0], 0)),
          WIND: Math.round(curWind),
          WLO: Math.round(wlo),
          WHI: Math.round(whi),
          RISE: minutes(num(r.daily.sunrise[0], 0)),
          SET: minutes(num(r.daily.sunset[0], 0)),
          ART: art
        });
      } catch (e) { console.log('weather error: ' + e); }
    };
    xhr.onerror = function () { console.log('weather request failed'); };
    xhr.ontimeout = function () { console.log('weather request timed out'); };
    xhr.open('GET', 'https://api.open-meteo.com/v1/forecast' +
      '?latitude=' + pos.coords.latitude + '&longitude=' + pos.coords.longitude +
      '&current=apparent_temperature,temperature_2m,weather_code,wind_speed_10m' +
      '&daily=weather_code,sunrise,sunset,precipitation_sum,wind_gusts_10m_max,temperature_2m_max,temperature_2m_min' +
      '&hourly=wind_speed_10m&forecast_days=1&timezone=auto&timeformat=unixtime' +
      '&temperature_unit=' + UNIT + '&wind_speed_unit=kmh');
    xhr.send();
  }, function (err) { console.log('location error: ' + err.message); },
  { timeout: 15000, maximumAge: 600000 });
}

Pebble.addEventListener('ready', update);
Pebble.addEventListener('appmessage', update);
