import fs from 'fs'; (0,eval)(fs.readFileSync('/tmp/sn/codec.js','utf8')+';globalThis.nokiaCodec=nokiaCodec')
const c=nokiaCodec(),d=fs.readFileSync('/tmp/sn/test/page.rgba'); c.begin(272,true); c.page(d,240,272); const r=c.paint(0,0,0,9000,1000)
fs.writeFileSync('/tmp/sn/test/out.bin',r.bytes); fs.writeFileSync('/tmp/sn/test/now.bin',new Uint8Array(c.mirror().now.buffer)); console.log(r.sizes,r.tiles,r.packed)
