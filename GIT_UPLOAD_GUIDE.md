# 上传改动到分支的操作指南（人类版）

> 给维护者手工操作用。AI 不会执行 commit / push（红线），上传永远由你亲手完成。
> 本文件本身也可以随时删掉。

---

## 〇、先用人话搞懂我们在干嘛（看懂这段，下面的命令就不是咒语了）

**现在的情况**：你电脑上有一堆 AI 改好的文件（还没上传），而合作者（美术）的 GitHub 仓库比你的本地**新**——他这几天传了新美术。

**目标**：把你本地的改动放到 GitHub 上一条"副本分支"里，让美术审阅后再合并——**而不是**直接覆盖他的新内容。

**为什么要绕一圈**：git 传东西的规矩是"先看齐对方的最新版，再叠加你的改动"。如果拿旧版本硬传，GitHub 会认为你要**删掉美术的新图**——这是整个流程里唯一能出大事故的地方，下面的每一步都是在避开它。

**几个词的人话**：

| 词 | 人话 |
|---|---|
| 提交 commit | 给当前所有改动拍一张"快照"，附一句说明文字 |
| 分支 branch | 平行宇宙。主线叫 `main`；我们把改动放进新分支 `fix/...`，主线原地不动 |
| stash | 把"还没拍快照的改动"打包塞进抽屉，换个地方再拿出来 |
| push | 把快照传上 GitHub |
| PR（Pull Request） | 在 GitHub 网页上点按钮，请求"把我的分支合进 main"。**合并权在美术手里**，你只负责递交 |
| PAT（访问令牌） | GitHub 的"专用密码"，设置里生成一次，push 时当密码用 |

**分工**：所有粘贴命令、点网页按钮的都是**你**；狐/肥鱼只负责改文件、写文档，**绝不替你 commit/push**。（如果想让 AI 先帮你把改动 commit 好省掉第 4 步，开口说一声即可；但 push 永远你亲手。）

## 一、照抄流程（每步：贴什么 → 会看到什么 → 怎么算成功）

打开 Git Bash（开始菜单搜 "Git Bash"），一段一段粘贴，**每段跑完再贴下一段**。

**第 0 步（只需一次）告诉 git 你是谁**

```bash
git config --local user.name "你的名字"
git config --local user.email "你的邮箱@example.com"
```

没有任何输出 = 成功（git 大多数命令成功时都不吭声，别等它回话）。

**第 1 步（每次上传前）核对两边进度**

```bash
git fetch origin
git log --oneline -3 origin/main
git status -sb
```

- 第 1 条：从 GitHub 拉最新目录清单，**不会改动你的任何文件**
- 第 2 条：显示远端最新三条提交（2026-11-26 时顶端是 `20a700e`，以后会变，以输出为准）
- 第 3 条：应看到 `## main...origin/main [behind 数字]` 和一排 `M` 开头的文件——意思是"你本地落后了，而且有一堆没上传的改动"，正是我们要处理的状态

**第 2 步 收进抽屉 → 开新分支 → 倒出来**

```bash
git stash push -u -m "cx-wip"
git switch -c fix/cx-ai-and-parts origin/main
git stash pop
```

- 第 1 条：所有改动打包进抽屉（`-u` 连新建文件一起收）。成功会列出收起来的文件清单
- 第 2 条：从合作者的最新主线开出你的分支并切过去。成功显示 `Switched to a new branch 'fix/cx-ai-and-parts'`
- 第 3 条：把抽屉倒出来。**`cat_parts.txt` 大概率在这里报冲突（CONFLICT 字样）**——你们俩都改了它，属于预期内，不是事故。处理见第 3 步；没报冲突就直接跳到第 4 步

**第 3 步（只有 pop 报冲突才需要）解冲突**

报冲突的文件里会被 git 塞进三种记号：`<<<<<<<` 开头、`=======` 分隔、`>>>>>>>` 结尾。对 `cat_parts.txt` 的处理：**两边的行都保留**（美术的五阶段部件 + 我们的 `cx_cannon` 部件），把三种记号行删掉就行。改完后：

```bash
git add cat_parts.txt
git stash drop
```

拿不准就停手，来问狐/肥鱼（把文件内容贴过来），别猜。

**第 4 步 拍快照**

```bash
git status
git add -A
git commit -m "fix(cx): 全形态开炮、变身清状态、移动权重与扒皮阶段"
```

- `git status` 里绿色 = 会进快照的内容；个别文件显示"没有实际差异"忽略即可
- commit 成功会显示 `[fix/cx-ai-and-parts xxxxxxx] 说明文字` 加一行文件统计

**第 5 步 传上 GitHub（必须用下面这条长命令）**

```bash
git push https://github.com/JesterRomut/mewgenics-terminatrixMod.git HEAD:refs/heads/fix/cx-ai-and-parts
```

- **为什么这么长**：本地仓库的推送地址被故意改成 `no_push_allowed`（防 AI 手滑），所以短命令 `git push origin ...` 必定失败——不是你操作错了
- 首次 push 会弹 GitHub 登录：走浏览器授权即可；若在命令行里要密码，粘的是 **PAT**（见第二节），不是账号密码
- 成功标志：输出里有 `* [new branch]` 和一个 **Create a pull request** 链接

**第 6 步 网页上开 PR**

点那个链接（或到仓库页 → Pull requests → New pull request），base 选 `main`，compare 选 `fix/cx-ai-and-parts`，写两句说明，点 Create。**到这里你的活就干完了**，合不合并美术说了算。

**收尾**：`git switch main` 回到主线继续干活；你的改动已经安全躺在分支上。

## 二、生成 PAT（第 5 步要用的"专用密码"）

GitHub → 右上角头像 → Settings → Developer settings → Personal access tokens → Tokens (classic) → Generate new token → 勾 `repo` → 生成。**只显示一次**，复制存好；push 要密码时粘它。

---

以下为肥鱼写的详细参考版（内容与人话版一致，附完整排错表；两边有出入时以人话版为准）：

---

## 0. 先搞清楚三个事实（照抄会踩坑）

1. **`origin` 的 push 地址被写死成 `no_push_allowed`**
   `git push origin xxx` 一定失败。要推必须用**显式 URL**（见第 4 步）。
2. **本地 `main` 落后于远端**
   本地 `main` 停在 `7e729de`，远端已在 `20a700e`（2026-11-26，之后以 `git log origin/main -1` 输出为准）。
   如果直接在本地 `main` 上提交再推分支，PR 里会显示**"删掉了合作者的新美术"**——非常危险。
3. **没设置 git 身份**
   `user.name` / `user.email` 都是空的，`git commit` 会直接报错。

---

## 1. 设置身份（只需一次）

```bash
git config --local user.name "你的名字"
git config --local user.email "你的邮箱@example.com"
```

`--local` 只作用于这个仓库，不影响别的项目。

---

## 2. 同步远端

```bash
git fetch origin
git log --oneline -5 origin/main     # 确认远端最新提交
```

---

## 3. 把当前改动搬到"基于 origin/main 的新分支"

当前工作区有未提交的改动（数据、DLL、文档等）。用 stash 搬过去：

```bash
git stash push -u -m "cx-wip"
git switch -c fix/cx-ai-and-parts origin/main
git stash pop
```

- `-u` 表示连**未跟踪文件**（新文档、探针源码）一起 stash
- 新分支的起点是 `origin/main`，不会把合作者的提交"删掉"
- `stash pop` 如果提示冲突，见第 7 节

想换个分支名就把 `fix/cx-ai-and-parts` 改成你喜欢的。

---

## 4. 提交

```bash
git status                 # 确认要提交的内容
git add -A
git commit -m "fix(cx): 全形态开炮、变身清状态、移动权重与扒皮阶段"
```

> 如果 `git status` 里出现**没有实际差异**的文件（比如 `cat_parts.txt`、`swflist.gon.append` 只是换行符差异），`git add` 后不会产生改动，忽略即可。

---

## 5. 推送到远端分支（关键：用显式 URL）

```bash
git push https://github.com/JesterRomut/mewgenics-terminatrixMod.git HEAD:refs/heads/fix/cx-ai-and-parts
```

- `HEAD:refs/heads/分支名` = 把当前提交推到远端同名分支
- **不要**写 `git push origin ...`（push 地址是 `no_push_allowed`）

推成功后 GitHub 会打印一个 **Create a pull request** 链接，点开即可建 PR（目标选 `main`）。

---

## 6. 认证怎么过

本仓库的 `credential.helper = manager`（Git Credential Manager）：

- 一般会**弹出 GitHub 登录窗口**，走浏览器授权即可；
- 如果是在命令行里问用户名/密码：
  - 用户名 = GitHub 用户名
  - 密码 = **Personal Access Token**（不是账号密码）
  - 生成：GitHub → Settings → Developer settings → Personal access tokens → Tokens (classic) → 勾 `repo` → 生成后**只显示一次**，复制保存好

---

## 7. 排错表

| 报错 | 原因 | 处理 |
|---|---|---|
| `no_push_allowed` 相关 | 用了 `git push origin` | 改用第 5 步的显式 URL |
| `Please tell me who you are` | 没设身份 | 做第 1 步 |
| `Authentication failed` | 用了账号密码 | 改用 PAT |
| `non-fast-forward` | 远端分支已有别人提交 | `git pull --rebase <URL> 分支名` 后再推；**不要**随便 `--force` |
| `stash pop` 冲突 | 合作者也改过同一段 | 打开冲突文件，保留双方内容后 `git add 文件` → `git stash drop` |
| `Everything up-to-date` | 忘了 commit，或分支名写错 | `git log --oneline -1` 确认 |

---

## 8. 上传完回到 main 继续干活

```bash
git switch main
```

本地 `main` 不受影响（你的改动已经在分支上了）。

---

## 9. 红线（别踩）

- ❌ 不要 `git push` 到 `main`
- ❌ 不要 `git push --force`
- ❌ 不要修改 `csp/`、`TerminatrixMod/swfs/`、`*.fla` 里的美术内容（只允许**下载**合作者的新版本）
- ✅ 上传前先 `git fetch origin`，确认分支建立在 `origin/main` 之上

---

## 10. 一句话流程（懒人版）

```bash
git fetch origin
git stash push -u -m "cx-wip"
git switch -c fix/cx-ai-and-parts origin/main
git stash pop
git add -A
git commit -m "fix(cx): ..."
git push https://github.com/JesterRomut/mewgenics-terminatrixMod.git HEAD:refs/heads/fix/cx-ai-and-parts
git switch main
```
