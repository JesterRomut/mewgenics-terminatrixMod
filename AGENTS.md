Mewgenics内容mod，继原版就有的C-800和C-1000后加入C-X，你知道T-X是谁

@.agents/rules/coding.mdc ：写代码要看
@.agents/rules/localization.mdc ：写中文之外的语言时要看

结构:
  csp/：美术资产源文件，不要动
  .reference/：解包原版或其它mod的地方，不要传Git
  TerminatrixMod/：主要文件夹

技术栈:
  [Custom Status Framework](https://github.com/githubuser508/CustomStatusFramework)：用来追踪C-X的状态；仓库的README.md中有文档
  [MewCatPartFrameWork](https://github.com/Pseudonym-Tim/mew-cat-part-framework)：用来显示C-X的自定义身体部件；仓库的README.md中有文档

沟通:
  多探讨架构 灵感 设计 方案的合理性，因为人也可能犯错

Debug:
  Steam\Mewgenics\mod_logs可查看Mewjector logs

不准在项目目录里创建临时脚本污染目录
