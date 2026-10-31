"""Build player-facing plain-text chapters from the implemented rule specification."""
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]
source=(r/'docs/规则说明.md').read_text(encoding='utf-8')
sections=dict(re.findall(r'^## (.*?)\n(.*?)(?=^## |\Z)',source,re.M|re.S))
def chapter(name):
    body=sections[name];lines=[]
    for line in body.splitlines():
        if re.match(r'^\|[- :|]+\|$',line):continue
        if line.startswith('|'):
            fields=[s.strip() for s in line.strip('|').split('|')]
            if fields[0]=='牌型':continue
            line='：'.join(fields[:2])+'；'+fields[2]
        lines.append(line)
    return name+'\n\n'+'\n'.join(lines).strip()+'\n\n'
intro='默认桌规 v1 · 底分 1\n各地桌规存在差异，本游戏采用以下已实现规则。\n\n'
all_names=[n for n in sections if n!='测试与复现']
pages={'guide':intro+''.join(chapter(n) for n in all_names),
 'guide-kong':chapter('杠钱逐笔示例（底分 1）'),
 'guide-pay':chapter('支付')+chapter('胡牌支付、亮倒与包胡示例'),
 'guide-opening':chapter('实体开局与取牌（本游戏采用的开门方法）')}
for name,text in pages.items():(r/'Content/Rules'/f'{name}.txt').write_text(text,encoding='utf-8')
print('Built four player-facing rule chapters')
