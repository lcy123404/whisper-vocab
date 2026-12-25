"""Export a reviewed clean checkout. Never recurse over user files or build trees."""
from pathlib import Path
import subprocess,zipfile,hashlib
def git(*args):
    return subprocess.check_output(['git',*args])
if git('status','--porcelain'):
    raise SystemExit('Commit reviewed changes before packaging')
tag='v1.4.0-rc.1-review.3'
if git('rev-parse','HEAD')!=git('rev-parse',tag+'^{commit}'):
    raise SystemExit('Check out the reviewed candidate tag')
names=git('ls-tree','-r','-z','--name-only','HEAD').decode('utf8').rstrip('\0').split('\0')
dest=Path('dist');dest.mkdir(exist_ok=True)
base='Whisper-Public-'+tag
runtime=['README.md','TESTS.md','RELEASE.md','NOTICE.md','CHANGELOG.md','examples/sample.csv','词库模板.csv','词库生成提示词.txt',
         'assets/icon.svg','docs/appearance.png','docs/practice.png','docs/imported.png',
         'docs/整体使用手册.html','docs/词库制作与导入指南.html',
         'docs/donate/wechat.png','docs/donate/alipay.jpg',
         'licenses/JSON.txt','licenses/GCC.txt','licenses/GPL-3.txt','licenses/MinGW-w64.txt']
outputs=[]
for suffix,items in [('source',names),('Windows-x64',runtime+['Whisper.exe'])]:
    z=dest/(base+'-'+suffix+'.zip')
    with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED) as archive:
        for name in items:
            data=Path('dist/1.4/Whisper.exe').read_bytes() if name=='Whisper.exe' else git('show','HEAD:'+name)
            archive.writestr('Whisper/'+name,data)
    with zipfile.ZipFile(z) as archive:
        assert not archive.testzip()
        assert len(items)==len(archive.namelist())
        listing=dest/(base+'-'+suffix+'-files.txt')
        listing.write_text(''.join(hashlib.sha256(archive.read(n)).hexdigest()+'  '+n+'\n' for n in archive.namelist()),encoding='utf8')
    outputs.extend([z,listing])
(dest/'SHA256SUMS.txt').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n' for p in outputs),encoding='ascii')
