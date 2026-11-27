# 角色资产目录

每个角色使用独立的英文目录名。目录名同时作为稳定的角色 ID，显示名称可以单独修改。

| 角色 ID | 显示名称 | 用途 |
| --- | --- | --- |
| `Talulah` | 塔露拉 | 首个玩家角色，用于动画和渲染测试 |
| `OriginiumSlug` | 源石虫 | 首种杂兵，用于敌群和同屏渲染测试 |

| 路径 | 内容 |
| --- | --- |
| `AssetsSource/Characters/<CharacterId>/Spine/` | 获准使用的骨骼数据、atlas 和配套贴图。保留一套导出中的文件对应关系。 |
| `AssetsSource/Characters/<CharacterId>/Baked/` | 待导入 UE 的序列帧图集和帧信息，包括帧率、帧范围与脚底锚点。 |
| `Content/Characters/<CharacterId>/Animation/` | UE 导入后的动画和帧信息资产。 |
| `Content/Characters/<CharacterId>/Textures/` | UE 导入后的图集和贴图。 |
| `Content/Characters/<CharacterId>/Materials/` | 角色专用材质实例。公共播放材质放在 `Content/Characters/Shared/Materials/`。 |

塔露拉先验证待机、移动、攻击、死亡四个动作。资产命名使用 `T_Talulah_<Action>`（贴图）、`DA_Talulah_AnimationSet`（动画集）和 `MI_Talulah_Sprite`（材质实例）。动画集负责将统一动作名映射到实际素材的动画名或帧范围，战斗逻辑使用统一动作名。四个动作统一使用脚底锚点，以便检查切换动作时的跳位。
