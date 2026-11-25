Mewgenics C-X Terminatrix Mod

内容mod，继原版就有的C-800和C-1000后加入C-X，你知道T-X是谁

@.agents/rules/coding.mdc

结构:
  csp/：美术资产源文件，不要动
  .reference/：解包原版或其它mod的地方
  TerminatrixMod/：主要文件夹

技术栈:
  [Custom Status Framework](https://github.com/githubuser508/CustomStatusFramework)：用来追踪C-X的状态；仓库的README.md中有文档
  [MewCatPartFrameWork](https://github.com/Pseudonym-Tim/mew-cat-part-framework)：用来显示C-X的自定义身体部件；仓库的README.md中有文档

沟通:
  多探讨架构 灵感 设计 方案的合理性，因为人也可能犯错

红线:
  只留本地：不 commit、不 push、不改远程配置。维护者手动上传 git，AI 只改文件
  不动美术源文件/导出件：csp/、TerminatrixMod/swfs/、cat_parts_cx.fla（合作者＋Gemini 负责）
    其它问题能用 GON/DLL 解决就不要动 flash 资产；真需要动 swf/fla/clip 时写进待办交给维护者
  不改游戏安装目录。同步链：仓库 → 中转副本（AI 同步并校验）→ 游戏目录（维护者自己 cp）

交接:
  C-X_REQUIREMENTS_REVISED.md 是权威文档，接手先读 §0 摘要与 §7 红线
  完成一轮改动追加新章节；被证伪的旧结论挂“已证伪”标记，不要静默改写或删除

Debug:
  Steam\Mewgenics\mod_logs可查看Mewjector logs

不准在项目目录里创建临时脚本污染目录
