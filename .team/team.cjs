const fs=require('node:fs'),path=require('node:path'),cp=require('node:child_process'),crypto=require('node:crypto');
process.chdir(path.dirname(__dirname));
const active='.team/active.lock', history='.team/progress.jsonl';
const [cmd='status',actor,detail,next,extra]=process.argv.slice(2);
function fail(message){console.error(message);process.exit(1)}
function current(){try{return JSON.parse(fs.readFileSync(active,'utf8'))}catch(e){if(e.code==='ENOENT')return null;fail('Lock unreadable. Inspect before editing.')}}
function git(...args){return cp.execFileSync('git',args,{encoding:'utf8',windowsHide:true}).trimEnd()}
function status(){
 console.log(process.cwd(), '|',git('branch','--show-current')||'detached HEAD','|',git('log','-1','--oneline'));
 const lock=current();console.log(lock?'Editing: '+[lock.owner,lock.task,lock.start].join(' | '):'Available');
 const changes=git('status','--short','--untracked-files=normal');
 if(changes){
  const files=changes.split('\n');
  console.log(files.slice(0,12).join('\n'));
  if(files.length>12)console.log('Plus',files.length-12,'more. Run git status --short.');
 }
 if(fs.existsSync(history))for(const line of fs.readFileSync(history,'utf8').trim().split('\n').slice(-3)){if(line){const x=JSON.parse(line); console.log(x.date.slice(0,16),x.owner,x.head||'-',x.result,'Next:',x.next)}}
}
if(cmd==='status')status();
else if(cmd==='prompt'){
 console.log('Open this local Unreal project in your workspace: '+process.cwd());
 console.log(fs.readFileSync('.team/start.md','utf8').trim());
}else if(cmd==='claim'){
 if(!['Claude','Codex','Cursor','User'].includes(actor)||!detail||next)fail('claim Claude|Codex|Cursor|User "short task"');
 const x={owner:actor,task:detail,start:new Date().toISOString(),id:crypto.randomBytes(8).toString('hex'),base:git('rev-parse','--short','HEAD')};
 try{fs.writeFileSync(active,JSON.stringify(x),{flag:'wx'})}catch(e){if(e.code!=='EEXIST')throw e;status();fail('Already claimed. Read only.')}
 console.log('Claim ID (keep for finish):',x.id);
}else if(cmd==='finish'){
 const x=current();if(!x||x.id!==actor||!detail||!next||extra)fail('finish <your claim ID> "outcome, files and tests" "next task or blocker"');
 fs.appendFileSync(history,JSON.stringify({date:new Date().toISOString(),owner:x.owner,task:x.task,base:x.base,head:git('rev-parse','--short','HEAD'),result:detail,next})+'\n');
 fs.unlinkSync(active);console.log('Handoff saved. Available.');
}else fail('Use prompt, status, claim, or finish.');
