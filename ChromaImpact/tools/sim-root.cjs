const fs=require('node:fs'),path=require('node:path')
const root=[process.env.ASTER_SIM_ROOT,path.resolve(__dirname,'../../../aster-sim-4e3835f'),
  path.resolve(__dirname,'../../../aster-sim')].filter(Boolean).find(folder=>{
  const contract=path.join(folder,'src','sdk-compat.json')
  return fs.existsSync(contract)&&require(contract).abi.split('.').map(Number).slice(0,2).reduce((n,k)=>n*100+k,0)>=407
})
if(!root)throw Error('Set ASTER_SIM_ROOT to the Aster Desktop ABI 4.7+ checkout')
module.exports=name=>require(path.join(root,'src',name))
