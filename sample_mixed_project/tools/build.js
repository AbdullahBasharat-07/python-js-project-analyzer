const { spawnSync } = require('child_process');
const helper = require('./helper');
const cfg = require('../data/config.json');
spawnSync('python', ['scripts/report.py']);
console.log(helper.name(cfg));
