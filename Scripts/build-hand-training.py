"""Deterministic teaching bank, printable answers, and an offline visual trainer."""
from collections import Counter
from pathlib import Path
import argparse
import base64
import json
import random

ROOT = Path(__file__).resolve().parents[1]
RNG = random.Random(20261102)

def name(t):
    return ('中', '发', '白')[t-18] if t >= 18 else str(t % 9 + 1) + ('筒' if t < 9 else '条')

def text(hand):
    return ' '.join(map(name, hand))

def partition(hand, opened):
    counts = Counter(hand)
    if len(hand) != 14 - 3*len(opened) or max(Counter(hand + sum(opened, [])).values()) > 4:
        return None
    if not opened and all(n % 2 == 0 for n in counts.values()):
        return [[t,t] for t in sorted(counts) for _ in range(counts[t]//2)]
    def groups(rest):
        if not rest:
            return []
        t = min(rest)
        for group in ([t,t,t], [t,t+1,t+2] if t < 18 and t % 9 <= 6 else []):
            if not group or Counter(group) - rest:
                continue
            tail = groups(+(rest-Counter(group)))
            if tail is not None:
                return [group]+tail
        return None
    for t in sorted(counts):
        if counts[t] < 2:
            continue
        result = groups(+(counts-Counter([t,t])))
        if result is not None:
            return [[t,t]]+result
    return None

def waits(hand, opened):
    return [t for t in range(21) if partition(sorted(hand+[t]), opened)]

def winning(open_count=0, seven=False):
    while True:
        if seven:
            # Occasionally use four identical tiles as two pairs (dragon seven pairs).
            pairs = RNG.sample(range(21),7)
            if RNG.random() < .4:
                pairs[-1] = pairs[0]
            full = sorted(t for t in pairs for _ in range(2))
            opened = []
        else:
            groups = []
            for _ in range(4):
                if RNG.random() < .55:
                    t = RNG.randrange(2)*9 + RNG.randrange(7)
                    groups.append([t,t+1,t+2])
                else:
                    t = RNG.randrange(21)
                    groups.append([t]*3)
            # Exposed groups are pongs: this table does not allow chi.
            if any(len(set(g)) != 1 for g in groups[:open_count]):
                continue
            pair = RNG.randrange(21)
            opened = groups[:open_count]
            full = sorted(sum(groups[open_count:], [])+[pair,pair])
        if max(Counter(full+sum(opened,[])).values()) <= 4:
            return full, opened

def make_bank():
    bank, seen = [], set()
    for section in range(3):
        rows = []
        for i in range(24):
            while True:
                full, opened = winning(0 if section == 0 else i % 3, seven=i % 8 == 0)
                draw = RNG.choice(full)
                hand = full.copy()
                hand.remove(draw)
                if section == 0:
                    hand = full.copy()
                    if i % 2:
                        while True:
                            changed = full.copy(); changed[RNG.randrange(len(full))] = RNG.randrange(21); changed.sort()
                            if max(Counter(changed).values()) <= 4 and partition(changed,opened) is None:
                                hand = changed; break
                    draw = None
                elif section == 1 and i % 2:
                    bad = [t for t in range(21) if Counter(hand+sum(opened,[]))[t] < 4 and partition(sorted(hand+[t]),opened) is None]
                    if not bad:
                        continue
                    draw = RNG.choice(bad)
                elif section == 2:
                    draw = None
                    if i % 6 == 5:
                        for _ in range(300):
                            changed = hand.copy(); changed[RNG.randrange(len(hand))] = RNG.randrange(21); changed.sort()
                            if max(Counter(changed+sum(opened,[])).values()) <= 4 and not waits(changed,opened):
                                hand = changed; break
                        else:
                            continue
                    if len(waits(hand,opened)) > 6:
                        continue
                key = (section,tuple(hand),draw,tuple(map(tuple,opened)))
                if key not in seen:
                    seen.add(key); break
            rows.append(dict(section=section, hand=hand, draw=draw, opened=opened))
        RNG.shuffle(rows)
        bank.extend(rows)
    # Eight progressive entry cases: ordinary shape, missing pair, triplets,
    # seven pairs, and splitting a triplet. Later cases vary these structures.
    basics = [
        [0,1,2,3,4,5,9,10,11,15,16,17,18,18],
        [0,1,2,3,4,5,9,10,11,15,16,17,18,20],
        [0,0,0,4,4,4,10,10,10,16,16,16,20,20],
        [0,0,0,4,4,4,10,10,10,16,16,16,19,20],
        [0,0,2,2,5,5,10,10,13,13,16,16,18,18],
        [0,0,2,2,5,5,10,10,13,13,16,16,18,20],
        [10,11,11,11,12,13,14,15,15,16,17,18,18,18],
        [10,11,11,11,12,13,14,15,16,17,18,18,18,20],
    ]
    for i,hand in enumerate(basics):
        bank[i]=dict(section=0,hand=sorted(hand),draw=None,opened=[])
    # The user's exact concealed shape; the screenshot does not identify its open meld.
    # Choose a physically compatible declared pong for this constructed exercise.
    bank[24] = dict(section=1,hand=[10,11,11,11,12,13,14,15,16,17],draw=15,opened=[[18]*3])
    for i,q in enumerate(bank,1):
        q['id']=i
        q['waits']=waits(q['hand'],q['opened']) if q['section'] else []
        completed=sorted(q['hand']+([q['draw']] if q['draw'] is not None else []))
        q['parts']=partition(completed,q['opened']) if q['section'] != 2 else None
        q['win']=q['parts'] is not None
        q['waitParts']={str(t):partition(sorted(q['hand']+[t]),q['opened']) for t in q['waits']}
    assert len(bank)==72
    assert len({(q['section'],tuple(q['hand']),q['draw'],tuple(map(tuple,q['opened']))) for q in bank})==72
    return bank

INTRO = '''# 胡牌识别：72 题反复训练

本练习适用本工程[默认桌规 v1](规则说明.md)，面向刚入门、容易把手牌固定成某种分组的玩家。目标是看出一手牌是否能拆成合法结构，并能解释每一张牌去了哪里。题目为构造练习，不是实战胜率数据。

第一次先做第 1—8 题：读完下面的“拆牌方法”，不看答案，写下能否胡及具体分组，再到[答案册](胡牌识别训练答案.md)核对。答对且能逐张对账后再练速度；需要想很久就先不计时。[打开离线牌面练习](胡牌识别练习.html)可以先作答再揭晓，随机出题、选择全部听口，并重练本次错题；页面不联网、不保存长期成绩，关闭后本次记录清空。

## 拆牌方法

普通胡需要 **四个面子 + 一个对子作将**，面子是同花色顺子、刻子或杠。任意对子能作将。门清七对也是合法结构，四张相同可算两对。中发白不能组成顺子，筒和条不能跨花色相连，891 不能循环成顺子。本桌不能吃，所以题中已副露都明确给出碰，不能拆回来重组。

先数牌：无副露的胡牌形为 14 张；已碰一组时暗手成胡为 11 张，已碰两组时为 8 张。看“摸前手牌”的题要再加本题新摸牌，别漏加，也别加两遍。

第一步先假设一对将，把这两张拿出来；第二步从余牌最小的那种开始，尝试取刻子或顺子；第三步卡住就退回、换另一种拆法或换将。最后逐张对账，不能少用、多用、重复用。只有门清时才额外检查七对。

**不要把暗手的 333 锁死。** 三张同种可能是一刻，也可能是“一张参与顺子 + 两张作将”，甚至分配到多个顺子。看到 123、456、789 也不能立即永久锁死；它们可能和邻近牌重组。已碰出去的那一组才不能拆。

### 先看你刚才那手

暗手 `2条 3条 3条 3条 4条 5条 6条 7条 8条 9条`，新进 `7条`，已有一组碰。

```text
234条 | 33条（将） | 567条 | 789条 | 已碰的一组
```

2条进入 234，不需要再找一张2条；333 被拆成一张3条加对子33。第 25 题专门复练这个形状。为使题目完整，第 25 题假设已碰中中中；这不是从截图推断出的实际副露牌种。

### 三个高频小结构

以下都假设其余牌已经组成三组面子，中途没有物理第五张问题：

| 剩余四张 | 摸进哪张可完成“一个面子 + 一将” | 拆法 |
|---|---|---|
| 2223（同花色） | 1、3、4 | 123+22；222+33；234+22 |
| 2233（同花色） | 2、3 | 222+33；22+333 |
| 2345（同花色） | 2、5 | 22+345；234+55 |

小结构答案不能无条件套在整手牌上：其余组可能与它交叉重组，或已用掉第四张牌。最终仍检查整手。**听口按牌种数，不按分解条数**：同一张能用两种方式胡，答案只写一次。

## 怎样练出识别速度

| 组别 | 题号 | 练习目标 | 过关依据 |
|---|---|---|---|
| A | 1—24 | 看已经凑齐张数的牌，判能否胡 | 能给出合法拆分，而不只凭“很像” |
| B | 25—48 | 把新摸牌加入暗手，再判断 | 不漏新牌、不拆副露、不固定原刻子 |
| C | 49—72 | 枚举所有结构听口，也可能未听 | 不漏口、不多报，也不假设必定听牌 |

先每次做 8 题，逐题纠错；再按花色和顺序打乱复练，避免只背题号。初次先求正确和解释，第二轮记录个人耗时，第三轮才尝试缩短自己的稳定用时。没有统一的“几秒就算学会”，也不保证练完必然形成条件反射。

错题只归到具体原因：漏算新牌、将选错、固定了刻子、跨花色误拼、拆了已碰、漏查七对、把第五张当听口。隔一段时间重新做题，并说出拆法；只记住“这题选能胡”不算掌握。

**范围约定：所有题只考胡牌结构，B 组明确按自己摸进本题牌判断；不考炮胡倍率、亮倒、过胡、活张概率与行动时机。** C 组“听什么”指四张上限下的结构听口，没有给牌河，不能由答案断言墙里还有牌。实战炮胡还要检查本桌至少 2 倍等条件。普通结构与七对若都有拆法，写出任一合法结构即可；答案册示范一种，不要求和它的分组顺序一致。

## 题目

先写答案，再打开[独立答案册](胡牌识别训练答案.md)。每题的暗手已排序，只按筒、条、中发白排列，未替你划出面子。
'''

def prompt(q):
    return ('这副牌能组成胡牌结构吗？能则写出分组。' if q['section']==0 else
            f"自己新摸到 **{name(q['draw'])}**，能胡吗？能则写出分组。" if q['section']==1 else
            '找出全部结构听口；如果没有，写“未听牌”。')

def answers(q):
    def split(parts):
        return ' | '.join(text(g)+('（将）' if len(g)==2 and len(parts)!=7 else '') for g in parts)
    if q['section']==2:
        if not q['waits']:
            return '未听牌。逐一尝试 21 种牌后，没有一种能组成普通胡或合法七对。先检查将与未完成搭子，不能因为题目问听口就默认已经听牌。'
        return '听 '+text(q['waits'])+'。\n\n'+'\n'.join(f"- 进 {name(t)}：{split(q['waitParts'][str(t)])}。" for t in q['waits'])
    if q['win']:
        kind=('龙七对' if 4 in Counter(q['hand']).values() else '七对') if len(q['parts'])==7 else '普通胡'
        return f"能胡，{kind}。拆分：**{split(q['parts'])}**。"+(' 再加题给的已碰组。' if q['opened'] else '')
    if q['section']==1:
        return f"不能胡。{name(q['draw'])} 不在这副暗手的结构听口中。摸前实际听口：{text(q['waits']) or '无'}。不要只看新牌能接上局部搭子，要把剩余所有牌也分配完。"
    single_honors=[name(t) for t,n in Counter(q['hand']).items() if t>=18 and n==1]
    if single_honors:
        return '不能胡。'+ '、'.join(single_honors)+'各只有一张，既不能成字牌刻子或对子，也不能参加顺子；本题已经是完整张数，无法把这些牌留下不使用。七对也要求每张都配对。'
    suit_counts=[sum(t//9==suit for t in q['hand'] if t<18) for suit in range(2)]
    if any(n%3==1 for n in suit_counts):
        return '不能胡。数牌不能跨花色组面子：本题筒有 '+str(suit_counts[0])+' 张、条有 '+str(suit_counts[1])+' 张，其中有花色张数除以 3 余 1；普通胡每种花色应由若干三张组组成，最多一种花色另有两张将，余 1 就不成立。另经检查不满足七对，不能用七对绕过。'
    return '不能胡。花色张数看似能对上，但任何可作将的对子取出后，其余牌都无法全部拆成合法面子，也不满足门清七对。请逐个尝试对子；不能只看到一处能接顺就忽略剩牌。'

def outputs(bank):
    questions=[INTRO]
    solutions=['# 胡牌识别训练答案\n\n对应[72 道题目](胡牌识别训练.md)。建议先写出自己的分组，再核对；下面每个拆法都已逐张对账，已碰组始终按题目固定。成胡题给出一种可行拆法，找听口题给出每个听口的拆法。未胡题经完整结构枚举排除。\n']
    for q in bank:
        if (q['id']-1)%24==0:
            questions.append('\n## '+['A 组：能不能胡','B 组：新摸牌后能不能胡','C 组：找全听口'][q['section']]+'\n')
        opened='无' if not q['opened'] else '；'.join('碰 '+text(g) for g in q['opened'])
        questions.append(f"\n### 第 {q['id']} 题\n\n已副露：{opened}。\n\n暗手（{len(q['hand'])} 张）：`{text(q['hand'])}`\n\n{prompt(q)}\n")
        solutions.append(f"\n## 第 {q['id']} 题\n\n{answers(q)}\n")
    questions.append('\n## 练后自测与依据\n\n能否在没见过的题里换将、拆刻重组？能否检查每张牌只用一次？能否找全听口并区分结构听口与活张？若还需提示，回到对应错因练习，不必先追速度。\n\n规则依据：[默认桌规](规则说明.md)；判型校验：[MahjongCore.cpp](../Source/QuanDaJiaoTi/MahjongCore.cpp) 中的 Evaluate 与 Waits。题目及拆分由 `Scripts/build-hand-training.py` 固定种子生成，`Scripts/test-hand-training.cmd` 对全部 72 题和听口进行现有 C++ 引擎交叉校验。本文不采用其他麻将的振听、吃牌或七种不同对子限制。\n')
    return {'docs/胡牌识别训练.md':'\n'.join(questions),'docs/胡牌识别训练答案.md':'\n'.join(solutions),'docs/胡牌识别题库.json':json.dumps(bank,ensure_ascii=False,indent=2)+'\n'}

def main():
    args=argparse.ArgumentParser();args.add_argument('--check',action='store_true');opts=args.parse_args()
    bank=make_bank();files=outputs(bank)
    template=(ROOT/'Scripts/hand-training.html').read_text(encoding='utf-8')
    faces=['data:image/png;base64,'+base64.b64encode((ROOT/f'SourceArt/Faces/Face{t:02d}.png').read_bytes()).decode('ascii') for t in range(21)]
    files['docs/胡牌识别练习.html']=template.replace('/*QUESTION_BANK*/',json.dumps(bank,ensure_ascii=False)).replace('/*TILE_IMAGES*/',json.dumps(faces))
    for file,content in files.items():
        path=ROOT/file
        if opts.check:
            assert path.read_text(encoding='utf-8')==content, f'Out of date: {file}'
        else:
            path.write_text(content,encoding='utf-8')
    temp=ROOT/'Tests/bin';temp.mkdir(parents=True,exist_ok=True)
    rows=[]
    for q in bank:
        # Verify every possible draw, not merely the intended answer.
        hand=q['hand'];opened=q['opened']
        outcomes=[int(partition(sorted(hand+[t]),opened) is not None) for t in range(21)] if q['section'] else [int(q['win'])]
        fields=[q['id'],q['section'],len(hand),*hand,len(opened),*(g[0] for g in opened),q['draw'] if q['draw'] is not None else -1,len(outcomes),*outcomes]
        rows.append(' '.join(map(str,fields)))
        for parts in ([q['parts']] if q['parts'] else [])+list(q['waitParts'].values()):
            assert parts is not None
            extra=q['draw'] if parts is q['parts'] else next(int(t) for t,p in q['waitParts'].items() if p is parts)
            full=hand+([extra] if q['section'] else [])
            assert Counter(sum(parts,[]))==Counter(full)
            assert len(parts)==7 or (len(parts)==5-len(opened) and sum(len(g)==2 for g in parts)==1)
    (temp/'hand-training-cases.txt').write_text('\n'.join(rows)+'\n',encoding='utf-8')
    print('PASS 72 unique exercises, deterministic documents and exact decomposition accounting')

if __name__=='__main__':
    main()
