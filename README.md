# 桌面 FlyBird 游戏（凤凰牌小鸟）

《软件工程与项目管理》课程实践项目：使用 Qt 6 Graphics View 框架实现的桌面单机休闲游戏，玩法参考 Flappy Bird，含 7 套皮肤、昼夜切换、三档难度、金币与道具、连击成就、三存档位、分难度排行榜与成绩海报分享。

## 目录结构

```
FlyBird-phoenix-desktop_game/
├── 项目工程/          源码与资源（Qt 工程）
│   ├── *.cpp / *.h    源码（main、gamecontroller、gamescene、bird、pipe、pickup、fx、audiomanager、gameconfig、scorecounter）
│   ├── flybird-phoenix.pro   qmake 工程文件
│   ├── qrc.qrc        Qt 资源文件（贴图与音频内嵌）
│   ├── assets/        原始素材（images/skins、sound）
│   └── .qtcreator/    Qt Creator 工程配置
├── 项目文档/          课程交付文档
│   ├── 项目角色分配表、需求规格说明书、面向对象分析报告、面向对象设计报告
│   ├── 测试工作总结报告、测试用例、项目工作总结报告、软件使用说明书
│   └── 历史版本/      各文档的早期版本（V0.1、V0.2）
├── 安装程序/          FlyBird-phoenix 安装包
├── 测试/              测试用例清单与自动化测试脚本
│   ├── FlyBird_测试用例清单.md   黑盒、边界、兼容性、性能、响应、稳定性用例
│   ├── test_blackbox.py / test_boundary.py / test_compatibility.py
│   ├── test_performance.py / test_response.py
│   └── stability_monitor.py      长时间运行稳定性监测脚本
└── .gitignore        构建产物忽略规则
```

测试脚本依赖 Python 3 与标准库，运行方式见 `测试/FlyBird_测试用例清单.md` 中每条用例的执行说明。

## 构建方法

1. 使用 Qt Creator 打开 `项目工程/flybird-phoenix.pro`；
2. 选择 Qt 6.12.1 MinGW 64-bit 套件，执行 qmake 并构建（C++17）；
3. 运行目标 `flybird-phoenix`。贴图与音频已编译进 qrc，运行时无需外部素材。

运行环境：Windows 10（1809 及以上）/ Windows 11 64 位；依赖 Qt 6 官方运行库（Core、Gui、Widgets、Multimedia）。

## 文档版本

| 文档 | 当前版本 |
| --- | --- |
| 需求规格说明书 | V1.0 |
| 面向对象分析报告 | V1.0 |
| 面向对象设计报告 | V1.0 |
| 测试工作总结报告 | V1.0 |
| 测试用例 | V1.0 |

历史版本保存在 `项目文档/历史版本/` 目录，可用于对照文档迭代过程。
