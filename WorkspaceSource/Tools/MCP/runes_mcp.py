"""Read-only Runes Forgotten (D: copy) project tools. No network or arbitrary command execution."""
import json, sys, site, datetime
from pathlib import Path
here=Path(__file__).resolve().parent
cfg=json.loads((here/'paths.json').read_text(encoding='utf-8-sig'))
root=Path(cfg['game'])
site.addsitedir(cfg['packages'])
from mcp.server.fastmcp import FastMCP
m=FastMCP('runes-forgotten')
def read(file):
    return file.read_text(encoding='utf-8-sig')
@m.tool()
def goblin_status() -> dict:
    """Read current claim and the three most recent handoffs."""
    lock=root/'.team/active.lock'
    history=root/'.team/progress.jsonl'
    state=json.loads(read(lock)) if lock.exists() else {}
    state.pop('id',None)
    return {'active':state,'recent':[json.loads(s) for s in read(history).splitlines()[-3:]] if history.exists() else []}
@m.tool()
def goblin_assets(query:str='',limit:int=12) -> dict:
    """Search UE registry snapshot by path or class. Empty query returns counts only."""
    from collections import Counter
    idx=root/'Saved/GoblinAssets.json'
    if idx.exists():
        data=json.loads(read(idx))
        when=datetime.datetime.fromtimestamp(idx.stat().st_mtime).isoformat(timespec='minutes')
    else:
        data=[['/Game/'+f.relative_to(root/'Content').with_suffix('').as_posix(),f.suffix] for f in (root/'Content/GoblinDen').rglob('*') if f.suffix in ('.uasset','.umap')]
        when='filesystem only'
    matches=[row for row in data if query.casefold() in ' '.join(row).casefold()]
    return {'snapshot':when,'total':len(matches),'classes':dict(Counter(x[1] for x in matches)),'examples':matches[:max(1,min(limit,30))] if query else []}
@m.tool()
def goblin_guides(query:str) -> list:
    """Look up paths of shared specialist guides by short keyword."""
    return [line.split('\t') for line in read(root/'.team/skills.tsv').splitlines() if query.casefold() in line.split('\t')[0].casefold()][:12]
if __name__=='__main__':
    m.run(transport='stdio')
