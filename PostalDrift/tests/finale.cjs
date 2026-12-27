// Repeat the same cautious line in every car, with ordinary driving inputs.
// Keep the simple no-throttle reference policy in balance.cjs unchanged.
'use strict'
const fs=require('node:fs'),assert=require('node:assert/strict')
const {suite}=require('./balance.cjs')
const {plan}=require('./pilot.cjs')
const options={space:.166,temperature:892,look:.96,gold:50,hunt:false,tolerance:.05}
const results=[]
for(let car=0;car<7;car++){
  const [run]=suite({car,orders:[35],policy:r=>plan(r,options),step:1})
  assert(run.won,'car '+car+' could not win 6-6')
  assert.equal(run.duel.bump,0)
  results.push({car,stars:run.stars,seconds:run.time,lead:run.duel.gap,peak:run.top})
}
console.table(results)
fs.writeFileSync('build/qa/final-cars.json',JSON.stringify(results,null,2)+'\n')
