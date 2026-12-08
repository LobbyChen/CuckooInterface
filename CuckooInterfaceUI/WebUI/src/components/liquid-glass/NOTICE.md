# Liquid Glass UI

本目录下的组件逐字复制自 [bilalgursen/liquid-glass](https://github.com/bilalgursen/liquid-glass)（`src/components/liquid-glass/`），
遵循其 **MIT 许可证**（Copyright (c) 2026 Bilal Abdullah Gürşen），未做改写或移植。

按该技能包的硬性约束：本目录文件保持原样，仅通过组件公开的 props、`className` 与 `--glass-tint` CSS 变量进行定制；
着色器、玻璃材质与组件动效的改动不属于本项目职责。

- 引擎：单个共享 WebGL2 上下文，绘制整页玻璃后拷贝回各自 2D canvas。
- 组件行为：除 `GlassActionButton` / `GlassBadge` / `GlassSlideToConfirm` / `GlassCard` 外，其余依赖 `@ui-sdk/core` 与 `@ui-sdk/react`。
