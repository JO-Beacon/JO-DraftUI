import 'dart:async';
import 'dart:math' as math;
import 'dart:ui' as ui;

import 'package:flutter/foundation.dart';
import 'package:flutter/gestures.dart';
import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:jo_draftui/jo_draftui.dart';

void main() {
  runApp(const GalleryApp());
}

class GalleryApp extends StatefulWidget {
  const GalleryApp({super.key});

  @override
  State<GalleryApp> createState() => _GalleryAppState();
}

class _GalleryAppState extends State<GalleryApp>
    with SingleTickerProviderStateMixin {
  static const MethodChannel _windowChannel = MethodChannel('jodraft/window');

  late final AnimationController _theme = AnimationController(
    vsync: this,
    duration: const Duration(milliseconds: 180),
  );
  bool _dark = true;
  JoPalette _from = JoPalette.dark;
  JoPalette _to = JoPalette.dark;

  JoPalette get _palette =>
      JoPalette.lerp(_from, _to, Curves.easeOut.transform(_theme.value));

  @override
  void initState() {
    super.initState();
    _theme.addListener(() => setState(() {}));
    WidgetsBinding.instance.addPostFrameCallback(
      (_) => _sendCaption(JoPalette.dark),
    );
  }

  Future<void> _sendCaption(JoPalette p) async {
    try {
      await _windowChannel.invokeMethod<void>('setCaption', <String, int>{
        'caption': p.surface.toARGB32(),
        'text': p.text.toARGB32(),
        'border': p.border.toARGB32(),
        'dark': p.isDark ? 1 : 0,
      });
    } catch (_) {
      // 非 Windows 或没有这条通道，忽略
    }
  }

  void _toggleTheme() {
    setState(() {
      _from = _palette;
      _dark = !_dark;
      _to = _dark ? JoPalette.dark : JoPalette.light;
    });
    _theme.forward(from: 0);
    unawaited(_sendCaption(_to));
  }

  @override
  void dispose() {
    _theme.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final JoPalette p = _palette;
    return WidgetsApp(
      title: 'JO-DraftUI',
      color: p.bg2,
      builder: (context, child) => JoTheme(
        settings: JoSettings(isDark: p.isDark),
        palette: p,
        child: Overlay(
          initialEntries: [
            OverlayEntry(
              builder: (_) => Builder(
                builder: (BuildContext context) => ColoredBox(
                  color: JoTheme.of(context).bg2,
                  child: Gallery(onToggleTheme: _toggleTheme),
                ),
              ),
            ),
          ],
        ),
      ),
    );
  }
}

class Gallery extends StatefulWidget {
  const Gallery({super.key, required this.onToggleTheme});

  final VoidCallback onToggleTheme;

  @override
  State<Gallery> createState() => _GalleryState();
}

class _GalleryState extends State<Gallery> {
  bool toggle = true;
  int segment = 0;
  double sideWidth = 260;
  String world = '示例一';
  int selected = 2;
  int category = 0;
  bool taskCancelled = false;
  String status = '就绪';
  String keySpec = 'Ctrl+E';

  static const MethodChannel _cursorChannel = MethodChannel('jodraft/cursor');

  /// 图片光标的 DPI 版本：文件名后缀 + 缩放倍数。
  static const List<(String, double)> _cursorVariants = [
    ('@1x', 1.0),
    ('@1.25x', 1.25),
    ('@1.5x', 1.5),
    ('@2x', 2.0),
  ];

  final ScrollController _scroll = ScrollController();
  final TextEditingController _imeController = JoTextEditingController();
  Timer? _scrollTimer;
  Offset _anchor = Offset.zero;
  double _velocity = 0;
  double _accum = 0;
  int _lastTick = 0;
  bool _autoscroll = false;
  bool _middleHeld = false;
  bool _movedWhileHeld = false;
  bool _contextOpen = false;
  Offset _contextAt = Offset.zero;
  int _cursorId = 0;

  @override
  void initState() {
    super.initState();
    _imeController.value = const TextEditingValue(
      text: '示例组合中',
      selection: TextSelection.collapsed(offset: 5),
      composing: TextRange(start: 2, end: 5),
    );
    HardwareKeyboard.instance.addHandler(_onKey);
    WidgetsBinding.instance.addPostFrameCallback((_) {
      unawaited(_registerCursors());
    });
  }

  @override
  void dispose() {
    HardwareKeyboard.instance.removeHandler(_onKey);
    _scrollTimer?.cancel();
    _scroll.dispose();
    _imeController.dispose();
    super.dispose();
  }

  /// 把三组 PNG 的直通 RGBA 送给 Windows 宿主，由它做成光标。
  Future<void> _registerCursors() async {
    const Map<int, String> stems = <int, String>{
      1: 'pan_middle_vertical',
      2: 'pan_north',
      3: 'pan_south',
    };
    try {
      for (final MapEntry<int, String> entry in stems.entries) {
        final List<Map<String, Object>> images = <Map<String, Object>>[];
        for (final (String suffix, double scale) in _cursorVariants) {
          final ByteData data = await rootBundle.load(
            'assets/cursors/${entry.value}$suffix.png',
          );
          final ui.Codec codec = await ui.instantiateImageCodec(
            data.buffer.asUint8List(data.offsetInBytes, data.lengthInBytes),
          );
          final ui.FrameInfo frame = await codec.getNextFrame();
          final ui.Image image = frame.image;
          final ByteData? raw = await image.toByteData(
            format: ui.ImageByteFormat.rawStraightRgba,
          );
          images.add(<String, Object>{
            'scale': scale,
            'width': image.width,
            'height': image.height,
            'hotspotX': 16.0 * scale,
            'hotspotY': 16.0 * scale,
            'pixels': raw!.buffer.asUint8List(
              raw.offsetInBytes,
              raw.lengthInBytes,
            ),
          });
          image.dispose();
        }
        await _cursorChannel.invokeMethod<bool>('register', <String, Object>{
          'id': entry.key,
          'images': images,
        });
      }
    } catch (_) {
      // 非 Windows 或宿主没接通道：自动滚动照常，只是没有图片光标。
      if (defaultTargetPlatform == TargetPlatform.windows && mounted) {
        setState(() => status = '光标图未找到');
      }
    }
  }

  void _setCursor(int id) {
    if (_cursorId == id) return;
    _cursorId = id;
    unawaited(_applyCursor(id));
  }

  Future<void> _applyCursor(int id) async {
    try {
      await _cursorChannel.invokeMethod<void>('set', <String, int>{'id': id});
    } catch (_) {
      // 通道不可用（非 Windows）或 id 没注册：忽略，不打断交互。
    }
  }

  bool _onKey(KeyEvent event) {
    if (event is KeyDownEvent &&
        event.logicalKey == LogicalKeyboardKey.escape &&
        _autoscroll) {
      _stopAutoscroll();
      return true;
    }
    return false;
  }

  void _onPointerDown(PointerDownEvent event) {
    if (event.buttons & kSecondaryMouseButton != 0) {
      setState(() {
        _contextAt = event.position;
        _contextOpen = true;
      });
      return;
    }
    if (event.buttons & kMiddleMouseButton != 0) {
      if (_autoscroll) {
        _stopAutoscroll();
      } else {
        _startAutoscroll(event.position);
      }
      return;
    }
    if (_autoscroll) _stopAutoscroll();
  }

  void _onPointerMove(PointerMoveEvent event) {
    if (_autoscroll) _trackPointer(event.position);
  }

  void _onPointerHover(PointerHoverEvent event) {
    if (_autoscroll) _trackPointer(event.position);
  }

  void _onPointerUp(PointerUpEvent event) {
    if (!_middleHeld) return;
    _middleHeld = false;
    if (_movedWhileHeld) _stopAutoscroll();
  }

  void _onPointerSignal(PointerSignalEvent event) {
    if (_autoscroll && event is PointerScrollEvent) _stopAutoscroll();
  }

  /// 与 C++ 适配同一套手感：15px 死区，距离的 2.2 次方决定速度。
  void _trackPointer(Offset position) {
    final double distance = position.dy - _anchor.dy;
    if (distance.abs() <= 15.0) {
      _velocity = 0;
      _setCursor(1);
      return;
    }
    final double sign = distance > 0 ? 1.0 : -1.0;
    _velocity = (math.pow(distance.abs(), 2.2) * 0.000008 * sign)
        .clamp(-8.0, 8.0)
        .toDouble();
    if (_middleHeld) _movedWhileHeld = true;
    _setCursor(distance > 0 ? 3 : 2);
    _lastTick = DateTime.now().millisecondsSinceEpoch;
  }

  void _startAutoscroll(Offset position) {
    if (!_scroll.hasClients || _scroll.position.maxScrollExtent <= 0) return;
    setState(() {
      _autoscroll = true;
      _middleHeld = true;
      _movedWhileHeld = false;
      _anchor = position;
      _velocity = 0;
      _accum = 0;
      _lastTick = DateTime.now().millisecondsSinceEpoch;
      status = '自动滚动';
    });
    _setCursor(1);
    _scrollTimer?.cancel();
    _scrollTimer = Timer.periodic(
      const Duration(milliseconds: 16),
      (_) => _tick(),
    );
  }

  void _tick() {
    final int now = DateTime.now().millisecondsSinceEpoch;
    final int elapsed = (now - _lastTick).clamp(1, 50);
    _lastTick = now;
    if (_velocity == 0) return;
    _accum += _velocity * elapsed;
    final int step = _accum.truncate();
    _accum -= step;
    if (step == 0 || !_scroll.hasClients) return;
    final double max = _scroll.position.maxScrollExtent;
    final double next = (_scroll.offset + step).clamp(0.0, max);
    if (next != _scroll.offset) _scroll.jumpTo(next);
  }

  void _stopAutoscroll() {
    _scrollTimer?.cancel();
    _scrollTimer = null;
    if (!_autoscroll) return;
    setState(() {
      _autoscroll = false;
      _middleHeld = false;
      _movedWhileHeld = false;
      _velocity = 0;
      _accum = 0;
      status = '就绪';
    });
    _setCursor(0);
  }

  static const worlds = [
    (label: '示例一', value: '示例一'),
    (label: '示例二', value: '示例二'),
  ];

  static const items = ['基元', '按钮', '选择', '输入', '容器', '反馈'];

  /// 与 C++ 展厅同一组导航图标码点（Remix Icon）。
  static const String _navIconFamily = 'packages/jo_draftui/RemixIcon';
  static const List<IconData> navIcons = [
    IconData(0xF097, fontFamily: _navIconFamily),
    IconData(0xF3A8, fontFamily: _navIconFamily),
    IconData(0xEC5A, fontFamily: _navIconFamily),
    IconData(0xF0EE, fontFamily: _navIconFamily),
    IconData(0xF0EE, fontFamily: _navIconFamily),
    IconData(0xF0EE, fontFamily: _navIconFamily),
  ];

  @override
  Widget build(BuildContext context) {
    final p = JoTheme.of(context);
    return Stack(
      children: [
        Column(
          children: [
            JoMenuBar(
              menus: [
                JoMenu('布局', [
                  JoMenuItem(
                    '菜单项1',
                    onTap: () => setState(() => status = '菜单项1'),
                  ),
                  JoMenuItem(
                    '菜单项2',
                    onTap: () => setState(() => status = '菜单项2'),
                  ),
                  const JoMenuItem('', divider: true),
                  const JoMenuItem('菜单项3'),
                ]),
                JoMenu('菜单1', [
                  const JoMenuItem('菜单项4'),
                  const JoMenuItem('菜单项5'),
                ]),
                JoMenu('菜单2', [
                  JoMenuItem(
                    '菜单项6',
                    onTap: () => setState(() => status = '菜单项6'),
                  ),
                ]),
              ],
            ),
            Expanded(
              child: Row(
                children: [
                  _left(p),
                  JoSplitter(
                    palette: p,
                    width: sideWidth,
                    minWidth: 200,
                    maxWidth: 420,
                    defaultWidth: 260,
                    growsRight: false,
                    onResize: (w) => setState(() => sideWidth = w),
                  ),
                  Expanded(
                    child: Listener(
                      onPointerDown: _onPointerDown,
                      onPointerMove: _onPointerMove,
                      onPointerHover: _onPointerHover,
                      onPointerUp: _onPointerUp,
                      onPointerCancel: (_) => _stopAutoscroll(),
                      onPointerSignal: _onPointerSignal,
                      child: _center(p),
                    ),
                  ),
                ],
              ),
            ),
            JoStatusBar(left: status, right: '120 项'),
          ],
        ),
        if (_contextOpen) ...[
          Positioned.fill(
            child: GestureDetector(
              behavior: HitTestBehavior.opaque,
              onTap: () => setState(() => _contextOpen = false),
            ),
          ),
          Positioned(
            left: math.max(
              0,
              math.min(_contextAt.dx, MediaQuery.sizeOf(context).width - 208),
            ),
            top: math.max(
              0,
              math.min(_contextAt.dy, MediaQuery.sizeOf(context).height - 160),
            ),
            child: SizedBox(width: 200, child: _contextMenu(p)),
          ),
        ],
      ],
    );
  }

  Widget _left(JoPalette p) {
    return Container(
      width: sideWidth,
      decoration: BoxDecoration(
        color: p.surface,
        border: Border(right: JoShape.side(p.border)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Padding(
            padding: const EdgeInsets.all(JoSpace.s3),
            child: JoDropdown<String>(
              items: worlds,
              value: world,
              onChanged: (v) => setState(() => world = v),
            ),
          ),
          Container(height: 1, color: p.border),
          for (int i = 0; i < items.length; i++)
            JoListRow(
              title: items[i],
              leading: Icon(
                navIcons[i],
                size: 16,
                color: selected == i ? p.accent : p.secondary,
              ),
              selected: selected == i,
              onTap: () => setState(() => selected = i),
            ),
        ],
      ),
    );
  }

  Widget _center(JoPalette p) {
    return RawScrollbar(
      controller: _scroll,
      thumbVisibility: true,
      trackVisibility: true,
      thickness: 10,
      radius: Radius.zero,
      trackRadius: Radius.zero,
      thumbColor: p.secondary,
      trackColor: p.bg,
      trackBorderColor: p.border,
      crossAxisMargin: 4,
      mainAxisMargin: 4,
      minThumbLength: 24,
      interactive: true,
      child: SingleChildScrollView(
        controller: _scroll,
        padding: const EdgeInsets.all(JoSpace.s5),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Text(
                  'JO-DraftUI 控件展厅',
                  style: JoTheme.ui(context).copyWith(
                    fontSize: 18,
                    fontWeight: FontWeight.w700,
                    color: p.text,
                  ),
                ),
                const Spacer(),
                SizedBox(
                  width: 72,
                  child: JoButton(
                    text: p.isDark ? '深色' : '浅色',
                    bordered: true,
                    onTap: () {
                      widget.onToggleTheme();
                      setState(() => status = p.isDark ? '浅色主题' : '深色主题');
                    },
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '按钮',
              children: [
                JoField(
                  label: '文字按钮',
                  hint: '细线、直角',
                  child: Row(
                    children: [
                      JoButton(text: '保存', onTap: () {}),
                      const SizedBox(width: JoSpace.s2),
                      JoButton(text: '取消', onTap: () {}),
                      const SizedBox(width: JoSpace.s2),
                      JoButton(text: '删除', danger: true, onTap: () {}),
                    ],
                  ),
                ),
                JoField(
                  label: '状态按钮',
                  child: Row(
                    children: [
                      JoButton(text: '主要', color: p.accent, onTap: () {}),
                      const SizedBox(width: JoSpace.s2),
                      JoButton(text: '危险', danger: true, onTap: () {}),
                      const SizedBox(width: JoSpace.s2),
                      JoButton(text: '禁用', onTap: null),
                    ],
                  ),
                ),
                JoField(
                  label: '图标按钮',
                  child: Row(
                    children: [
                      JoIconAction(icon: JoIcons.add, tip: '新建', onTap: () {}),
                      JoIconAction(
                        icon: JoIcons.close,
                        tip: '关闭',
                        onTap: () {},
                      ),
                      JoIconAction(
                        icon: JoIcons.check,
                        tip: '主行动',
                        inverted: true,
                        onTap: () {},
                      ),
                    ],
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '选择',
              children: [
                JoField(
                  label: '分段',
                  child: JoSegment<int>(
                    options: const [
                      (label: '全部', value: 0),
                      (label: '地形', value: 1),
                      (label: '道具', value: 2),
                    ],
                    value: segment,
                    onChanged: (v) => setState(() => segment = v),
                  ),
                ),
                JoField(
                  label: '开关',
                  hint: '文字样式，不用滑块',
                  child: JoToggle(
                    on: toggle,
                    onChanged: (v) => setState(() => toggle = v),
                  ),
                ),
                JoField(
                  label: '下拉',
                  child: SizedBox(
                    width: 200,
                    child: JoDropdown<String>(
                      items: worlds,
                      value: world,
                      onChanged: (v) => setState(() => world = v),
                    ),
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '列表行',
              children: [
                JoListRow(
                  title: '示例项一',
                  subtitle: '32×24',
                  selected: true,
                  onTap: () {},
                ),
                JoListRow(title: '示例项二', subtitle: '32×12', onTap: () {}),
                const JoListRow(title: '不可用'),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '色板',
              children: [
                JoField(
                  label: '暗 · 机器',
                  child: Row(
                    children: [
                      _swatch(JoPalette.dark.bg),
                      _swatch(JoPalette.dark.bg2),
                      _swatch(JoPalette.dark.surface),
                      _swatch(JoPalette.dark.border),
                      _swatch(JoPalette.dark.text),
                      _swatch(JoPalette.dark.secondary),
                      _swatch(JoPalette.dark.accent),
                    ],
                  ),
                ),
                JoField(
                  label: '明 · 纸',
                  child: Row(
                    children: [
                      _swatch(JoPalette.light.bg),
                      _swatch(JoPalette.light.bg2),
                      _swatch(JoPalette.light.surface),
                      _swatch(JoPalette.light.border),
                      _swatch(JoPalette.light.text),
                      _swatch(JoPalette.light.secondary),
                      _swatch(JoPalette.light.accent),
                    ],
                  ),
                ),
                JoField(
                  label: '当前',
                  child: Row(
                    children: [
                      _swatch(p.bg),
                      _swatch(p.bg2),
                      _swatch(p.surface),
                      _swatch(p.border),
                      _swatch(p.text),
                      _swatch(p.secondary),
                      _swatch(p.accent),
                    ],
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '输入框',
              children: [
                JoField(
                  label: '示例字段',
                  child: SizedBox(
                    width: 220,
                    child: JoTextInput(initial: '示例文本'),
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '输入状态',
              children: [
                JoField(
                  label: '密码',
                  child: SizedBox(
                    width: 220,
                    child: JoTextInput(initial: '示例密码', obscureText: true),
                  ),
                ),
                JoField(
                  label: '禁用',
                  child: SizedBox(
                    width: 220,
                    child: JoTextInput(initial: '禁用示例', enabled: false),
                  ),
                ),
                JoField(
                  label: '错误',
                  child: SizedBox(
                    width: 220,
                    child: JoTextInput(initial: '错误示例', error: true),
                  ),
                ),
                JoField(
                  label: 'IME',
                  child: SizedBox(
                    width: 220,
                    child: JoTextInput(controller: _imeController),
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '卡片行',
              children: [
                Padding(
                  padding: const EdgeInsets.all(JoSpace.s3),
                  child: Row(
                    children: [
                      Expanded(
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Text(
                              '示例项目',
                              style: JoTheme.ui(context)
                                  .copyWith(fontSize: 14, color: p.text),
                            ),
                            Text(
                              '副标题示例',
                              style: JoTheme.meta(context)
                                  .copyWith(color: p.secondary),
                            ),
                          ],
                        ),
                      ),
                      JoButton(text: '编辑', bordered: true, onTap: () {}),
                      const SizedBox(width: JoSpace.s2),
                      JoButton(
                        text: '删除',
                        bordered: true,
                        danger: true,
                        onTap: () {},
                      ),
                    ],
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '对话框场景',
              children: [
                Padding(
                  padding: const EdgeInsets.all(24),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        '编辑名称',
                        style: JoTheme.ui(context).copyWith(
                          fontSize: 17,
                          fontWeight: FontWeight.w600,
                          color: p.text,
                        ),
                      ),
                      const SizedBox(height: JoSpace.s2),
                      Text(
                        '对话框内容区域',
                        style: JoTheme.ui(context)
                            .copyWith(fontSize: 12, color: p.secondary),
                      ),
                      const SizedBox(height: JoSpace.s3),
                      SizedBox(
                        width: double.infinity,
                        child: JoTextInput(initial: '示例值'),
                      ),
                      const SizedBox(height: JoSpace.s3),
                      Row(
                        mainAxisAlignment: MainAxisAlignment.end,
                        children: [
                          SizedBox(
                            width: 100,
                            child: JoButton(
                              text: '取消',
                              bordered: true,
                              onTap: () {},
                            ),
                          ),
                          const SizedBox(width: JoSpace.s2),
                          SizedBox(
                            width: 100,
                            child: JoButton(
                              text: '确定',
                              bordered: true,
                              color: p.accent,
                              onTap: () {},
                            ),
                          ),
                        ],
                      ),
                    ],
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '任务进度',
              children: [
                _taskRow(
                  context,
                  p,
                  '下载资源包  45%',
                  0.45,
                  cancelled: taskCancelled,
                  showCancel: !taskCancelled,
                  onCancel: () => setState(() => taskCancelled = true),
                ),
                Container(height: 1, color: p.border),
                _taskRow(context, p, '校验文件  100%', 1.0),
                Container(height: 1, color: p.border),
                _taskRow(context, p, '安装失败  60%', 0.60, error: true),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '右键菜单示例',
              children: [
                SizedBox(
                  height: 154,
                  child: Align(
                    alignment: Alignment.topLeft,
                    child: Padding(
                      padding: const EdgeInsets.all(JoSpace.s2),
                      child: SizedBox(
                        width: 200,
                        child: JoPopupPanel(
                          child: Column(
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              JoPopupRow(label: '剪切', onTap: () {}),
                              JoPopupRow(label: '复制', onTap: () {}),
                              JoPopupRow(label: '粘贴', onTap: () {}),
                              Padding(
                                padding: const EdgeInsets.symmetric(
                                  vertical: 4,
                                ),
                                child: Container(height: 1, color: p.border),
                              ),
                              JoPopupRow(label: '全选', onTap: () {}),
                            ],
                          ),
                        ),
                      ),
                    ),
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '分类行',
              children: [
                for (int i = 0; i < 6; i++)
                  _categoryRow(context, p, i, '分类${'一二三四五六'[i]}'),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '字段行',
              children: [
                JoField(
                  label: '示例字段',
                  hint: '字段说明',
                  child: SizedBox(
                    width: 220,
                    child: JoTextInput(initial: '示例值'),
                  ),
                ),
              ],
            ),
            const SizedBox(height: JoSpace.s5),
            SizedBox(
              width: double.infinity,
              child: JoSection(
                title: 'Markdown',
                children: [
                  Padding(
                    padding: const EdgeInsets.all(JoSpace.s4),
                    child: SizedBox(
                      width: double.infinity,
                      child: JoMarkdown(
                        data:
                            '# JO-DraftUI\n\n'
                            '纸与线：平、直、细、静。\n\n'
                            '- 1px 线分隔一切\n'
                            '- 强调色只给当前和可操作',
                        style: JoTheme.ui(context)
                            .copyWith(fontSize: 12, height: 1.6, color: p.text),
                      ),
                    ),
                  ),
                ],
              ),
            ),
            const SizedBox(height: JoSpace.s5),
            JoSection(
              title: '快捷键输入',
              children: [
                JoField(
                  label: '截图',
                  hint: '点击后按组合键',
                  child: SizedBox(
                    width: 200,
                    child: JoKeyField(
                      spec: keySpec,
                      onChanged: (v) => setState(() {
                        keySpec = v;
                        status = '快捷键已设置';
                      }),
                    ),
                  ),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }

  Widget _contextMenu(JoPalette p) {
    void pick(String label) {
      setState(() {
        status = label;
        _contextOpen = false;
      });
    }

    return JoPopupPanel(
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          JoPopupRow(label: '剪切', onTap: () => pick('剪切')),
          JoPopupRow(label: '复制', onTap: () => pick('复制')),
          JoPopupRow(label: '粘贴', onTap: () => pick('粘贴')),
          Padding(
            padding: const EdgeInsets.symmetric(vertical: 4),
            child: Container(height: 1, color: p.border),
          ),
          JoPopupRow(label: '全选', onTap: () => pick('全选')),
        ],
      ),
    );
  }

  Widget _swatch(Color color) {
    return Container(
      width: 28,
      height: 20,
      margin: const EdgeInsets.only(right: JoSpace.s1),
      decoration: BoxDecoration(
        color: color,
        border: Border.all(color: const Color(0x33FFFFFF), width: 1),
      ),
    );
  }

  Widget _taskRow(
    BuildContext context,
    JoPalette p,
    String label,
    double value, {
    bool error = false,
    bool cancelled = false,
    bool showCancel = false,
    VoidCallback? onCancel,
  }) {
    final Color danger = p.danger;
    return Padding(
      padding: const EdgeInsets.symmetric(
        horizontal: JoSpace.s3,
        vertical: JoSpace.s2,
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Expanded(
                child: Text(
                  cancelled ? '下载资源包  已取消' : label,
                  style: JoTheme.ui(context)
                      .copyWith(fontSize: 12, color: error ? danger : p.text),
                ),
              ),
              if (showCancel && onCancel != null)
                JoButton(text: '取消', bordered: true, onTap: onCancel),
            ],
          ),
          const SizedBox(height: 6),
          Container(
            height: 6,
            color: p.border,
            child: FractionallySizedBox(
              alignment: Alignment.centerLeft,
              widthFactor: cancelled ? 0 : value,
              child: ColoredBox(color: error ? danger : p.accent),
            ),
          ),
        ],
      ),
    );
  }

  Widget _categoryRow(
    BuildContext context,
    JoPalette p,
    int index,
    String label,
  ) {
    final bool selected = category == index;
    return JoTap(
      onTap: () => setState(() => category = index),
      builder: (BuildContext context, bool hover, bool down) {
        return Container(
          height: 34,
          padding: const EdgeInsets.only(left: 16),
          alignment: Alignment.centerLeft,
          decoration: BoxDecoration(
            color: selected
                ? p.bg
                : (hover ? p.text.withValues(alpha: 0.09) : null),
            border: Border(
              left: BorderSide(color: selected ? p.accent : p.border, width: 1),
            ),
          ),
          child: Text(
            label,
            style: JoTheme.ui(
              context,
            ).copyWith(fontSize: 13, color: selected ? p.accent : p.secondary),
          ),
        );
      },
    );
  }
}
