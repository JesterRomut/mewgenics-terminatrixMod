# 给接盘，啊不对，合作的人看的

LLM只能提醒用户改这个文件，不准擅自改

C-X Mod

## 我们的目标

让C-X可在游戏中被正常遭遇并战斗（家园boss？事件boss都可以）

## 环境

1. 需要Mewtator、Mewjector
2. 前置Mod：[MewCatPartFrameWork](https://www.nexusmods.com/mewgenics/mods/489) [GitHub仓库](https://github.com/Pseudonym-Tim/mew-cat-part-framework)
3. 在mod目录创建`Terminatrix/`目录的Link（方便反映修改和提交Git）

进入战斗（如Mewgenics Debug页面后进入Combat Debug），控制台输入`spawn Terminatrix`召唤c叉

## 当前进度

机制:
  变成四个小波斯：露西 莫拉那 棉花糖 爱丽丝
  等离子炮:
    充能后挨打十次会炸膛，鼓励玩家揍她
  `C-X_CONCEPT.md`为早期设计，仅供参考
身体部件：
  没扒皮全套
  扒皮全套（未实装）
  没做中间的过度
文本：
  `text/combined.csv.append`全是人机写的需要修改成更符合哈基因的文本

## 当前问题

C-X现在没法在每轮的最后一个回合使用它的等离子炮开火

我现在把它露西形态的round_end_bonusturn_pattern删得只剩下*TX_PlasmaCannon_Fire了（没有MCBlizzard）也换了各种比如说`move_and_do_priority`、`do_priority`、`do_best_multiple`，结果它在每轮最后一回合还是会用MCBlizzard，我怀疑问题没出在技能上，可能是AI根本就没识别到round_end_bonusturn_pattern

明明n个版本前它还能开火的我不知道为什么
