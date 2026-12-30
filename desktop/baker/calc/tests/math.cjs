const assert = require('node:assert/strict')
const run = require(process.argv[2] || "../engine.cjs")
const fs = require('node:fs')
const cases = fs.readFileSync(__dirname+'/../src/Main.qml','utf8').split('\n').filter(line=>line.trim().startsWith('["'))
assert.equal(cases.length,12)
for (const row of cases) {
  const [mode,icon,examples] = JSON.parse(row.trim().replace(/,$/,''))
  for (const example of examples) {
    const input = example.split('|')[1]
    assert.doesNotMatch(run({mode,input}),/undefined|NaN/,example)
  }
}
assert.equal(run({input:'sin(30)'}),'0.5')
assert.equal(run({input:'sin(pi/2)',angle:'RAD'}),'1')
assert.equal(run({input:'1/3',display:'Fraction'}),'1/3')
assert.equal(run({input:'Ans*3'}),'1')
assert.equal(run({input:'x^2;0;3',mode:'Calculate'}),'9')
assert.equal(run({input:'det([[1,2],[3,4]])'}),'-2')
assert.equal(run({input:'normalCDF(0,0,1)'}),'0.5')
assert.equal(run({input:'1,0,-4;<',mode:'Inequality'}),'(-2, 2)')
assert.deepEqual(JSON.parse(run({input:'roots([1,-10,35,-50,24])'})).sort(),[1,2,3,4])
assert.throws(()=>run({input:'evaluate(42)'}))
assert.throws(()=>run({input:'x;0;1000;1',mode:'Table'}))
console.log('Calculator examples and numerical checks passed')
