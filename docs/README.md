# 给接盘，啊不对，合作的人看的

LLM只能提醒用户改这个文件，不准擅自改

更新日期：自己查commit history

开发时可在mod目录创建`Terminatrix/`目录的Link，方便反映修改和提交Git

## TODO

* 额外回合的专门行为：现在额外回合做了一堆调整，但是还是有一系列问题，A哥要困死了
* ~~等离子炮太超模了得削：可能要加入预警 / 改数值~~ 现在体感上她开炮前不会走动，空枪挺多的<-目前调整了穿盾，如果己方有合金甲还ok，摘合金甲要重新考虑
* 随机变身顺序：现在是固定顺序Lucy → Morana → Marshmallow →Alice，这个优先级不高，好像也难做
* 诊断用的代码要删掉：测试用的记录程序（应该是`turnkind\_probe.cpp`）还在 mod 里，**正式发布前得让肥鱼和狐狸摘掉**
* C-X跟激进老鼠打架会莫名炸膛，不知道为什么

## 概念之外的设计落地细节

变身时清掉身上的状态：
实测里己方小丑的强化技能会给己方猫上淬毒，淬毒层数一高再加上多段普攻导致毒叠得太快，四个形态还没展示完就先被毒死了；玩家挂在她身上的减益也会被一起清掉，等于每次变身自带一次牧师的净化。
如果觉得这样太强可以修改。

数值改成和基础小 boss 一个水平（全5），否则原来的数值太高打不过

友方八百在己方全员合金甲的情况下好像还没那么容易误伤，感觉误伤率不如手雷

## 通报消息文案

### 正常播报

intro
> Good morning folks, and uh, another robotic cat has teleported in and she's equipped with a variety of such mechanical things, so don't forget to fill your coffins with heavy weapons.

repeat
> Well, the third robotic cat has joined in and is trying to kill both cats and machines. If you are out of hydrogen batteries and strong magnets, uh, good luck then.

### 女音（设定为C-X劫持电台）

> "Good morning, folks, and uh, another robotic cat has teleported in, equipped with a variety of mechanical things. So don't forget to fill your coffins with heavy weapons... [停顿 0.4s，压低/冷笑] ...You're going to need them."

repeat（重复到达）

> "Well, the third robotic cat has joined in and is trying to kill both cats and machines. If you are out of hydrogen batteries and strong magnets... [停顿 0.4s，冷淡] ...uh, good luck then. Not that it matters."

我也录了一版我的声音也难听怎么办啊
我就不换了，如果觉得还是我的舒服可以直接换
