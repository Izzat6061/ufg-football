// UFG_MODIFIED_NOTICE: 20.14 reuse the club kit charts on the complete original rig.
const fs=require('fs'),input=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));
require('./media_uniform_uv')(input.parts,input.weights);
require('./club_kit_uv')(input.parts,input.weights,process.argv[3]);
require('./media_uniform_uv').merge(input.parts,input.weights);
process.stdout.write(JSON.stringify(input));
