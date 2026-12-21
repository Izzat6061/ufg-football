// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// User-requested removal of the two legacy black alpha-fence overlays only.
const fs=require('fs'),{parse}=require('./bake_stadium_ao');
const [input,output]=process.argv.slice(2);if(!output||input===output)throw Error('Pass separate input/output ASE paths');
const blocks=parse(fs.readFileSync(input,'utf8'));
const remove=new Set(['floor01hekje01','floor02hekje01']);let removed=0;
const result=blocks.filter(b=>{if(!remove.has(b.name))return true;if(b.material!==29||b.faces.length!==18)throw Error('Unexpected fence geometry');removed++;return false;});
if(removed!==2)throw Error('Expected exactly two legacy fence overlays');
fs.writeFileSync(output,result.map(b=>b.raw).join(''));
console.log('Removed only two legacy black fence overlays (36 triangles); concrete, stairs, crowd panels, pitch and camera untouched');
