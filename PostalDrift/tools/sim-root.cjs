const fs=require('node:fs'),path=require('node:path')
const root=path.resolve(process.env.ASTER_SIM_ROOT||path.join(__dirname,'../../../aster-sim'))
const contract=path.join(root,'src','sdk-compat.json')
if(!fs.existsSync(contract)||require(contract).abi!=='5.0.0')
  throw Error('Set ASTER_SIM_ROOT to the Aster simulator source for ABI 5.0.0.')
module.exports=name=>require(path.join(root,'src',name))
module.exports.root=root
