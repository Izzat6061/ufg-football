// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Current shader/source-photo probe; no external old ZIP or Playwright installation.
const cp=require('child_process'),path=require('path');
cp.execFileSync('powershell.exe',['-NoProfile','-ExecutionPolicy','Bypass','-File',path.join(__dirname,'verify_shaders.ps1')],{stdio:'inherit'});
