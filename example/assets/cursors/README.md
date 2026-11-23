# Chromium 平移光标

这三组光标来自 Chromium：

- 来源：https://github.com/chromium/chromium/tree/main/ui/resources/cursors
- 原始文件：pan_middle_vertical.cur、pan_north.cur、pan_south.cur
- 许可：BSD 3-Clause，Copyright 2015 the Chromium Authors

它们只用于中键自动滚动的光标。

## 现在的文件

`pan_*@1x.png` 是从原始 `.cur` 转出的 32×32 RGBA 位图；`@1.25x`、
`@1.5x`、`@2x` 是 40/48/64 像素的放大版本，给高 DPI 用。热点都在图片
正中心：16/20/24/32 像素。

`.cur` 原件和 `resources.rc` 里的 CURSOR 条目已删除：图片光标由
`WindowHost::register_cursor()` 从 PNG 加载，跨平台只认位图 + 热点。
