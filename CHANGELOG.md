## 0.1.1

- 补全字重声明：思源黑体注册 400 / 500 / 700，思源等宽注册 400 / 700。同一份可变字体文件按字重注册，标题与 Markdown 粗体才取得到真字重，不再靠合成加粗

## 0.1.0

- 初始版本：JoPalette、JoFonts、JoSpace、JoShape、JoTheme
- 基础控件：JoTap、JoTooltip、JoButton、JoIconAction、JoSegment、JoSection、JoField、JoToggle、JoSplitter
- 菜单与弹出层：JoMenuBar、JoPopupPanel、JoPopupRow
- 选择与反馈：JoDropdown、JoListRow、JoStatusBar
- 内置 Remix Icon 字体与常量
- 随包提供思源黑体、思源宋体、思源等宽；`JoSettings` 可覆盖字体族
- spec/tokens.json 作为唯一事实来源，测试逐项比对 Dart 常量
