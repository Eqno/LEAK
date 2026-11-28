# LEAK

明日方舟同人俯视角幸存者原型。用 Unreal Editor 打开 [LEAK.uproject](LEAK/LEAK.uproject) 即可进入工程。

## 试玩 90 秒切片

在 UE 5.8 编辑器中点击 **Play**。用 **WASD** 移动，塔露拉会自动朝最近源石虫挥斩。靠近青色经验点（作战记录）即可拾取，升级时点击一张战备卡继续战斗。

默认战场是萨米雪林。试玩跨区折返时，可以在起点路口的刻纹木桩旁留下一枚作战记录，沿雪径直跑约 10 秒，再斜穿地块交角折返。沿途观察雪径接缝，回到同一根木桩旁拾取记录，经验应只增加一次。

周期性范围装置的黄色预警环会跟随角色 0.5 秒，随后橙色脉冲波从锁定位置扩散；升至 2 级后，移动路径会留下地面灼燃残迹。技力蓄满 60 秒后，朝目标方向移动并按 **空格** 施放塔露拉三技能 **日冕重烈**。生存满 90 秒即作战完成，结算界面可点击 **重新开始**。

> 注：当前 90 秒灰盒界面中的部分旧标签（如“放热器”“制式军刀”“撤离”）将在第二阶段重构配置与 UI 时统一替换为最新设计文档中的明日方舟术语。

| 目录 | 用途 |
| --- | --- |
| `Docs/` | [玩法总纲](Docs/GAME_DESIGN.md)、[干员设计](Docs/OPERATORS.md)、[武器与装置](Docs/WEAPONS_AND_DEVICES.md)、[收藏品](Docs/COLLECTIBLES.md)、[敌方单位](Docs/ENEMIES.md)与 [UE 实现方案](Docs/IMPLEMENTATION_PLAN.md) |
| `AssetsSource/Characters/` | 按角色保存 Spine 骨骼、图集和贴图，见[角色资产目录规范](AssetsSource/Characters/README.md) |
| `LEAK/Content/` | UE 工程资产。导入角色时再创建对应的 `Characters/<角色 ID>/` 目录 |
| `LEAK/Source/` | C++ 游戏模块和构建目标 |
| `LEAK/Config/` | 引擎、游戏和输入的默认配置 |
