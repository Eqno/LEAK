# 角色资产目录

每个角色使用独立的英文目录名。目录名同时作为稳定的角色 ID，显示名称可以单独修改。

设计清单中的 5 名干员各有默认服装的战斗正面（`Front`）、战斗背面（`Back`）和基建（`Base`）模型，分别保存在角色的 `Spine/` 子目录下。正面与背面使用同名文件，导入时各用独立目录。5 套基建模型的 PRTS 原始 PNG 均比图集标注尺寸小，二者宽高比一致。

| 角色目录 | PRTS 来源 | 模型编号 |
| --- | --- | --- |
| [Talulah](Talulah/Spine/) | [塔露拉](https://prts.wiki/w/%E5%A1%94%E9%9C%B2%E6%8B%89) | `char_4247_oxi` |
| [Exusiai](Exusiai/Spine/) | [能天使](https://prts.wiki/w/%E8%83%BD%E5%A4%A9%E4%BD%BF) | `char_103_angel` |
| [Ifrit](Ifrit/Spine/) | [伊芙利特](https://prts.wiki/w/%E4%BC%8A%E8%8A%99%E5%88%A9%E7%89%B9) | `char_134_ifrit` |
| [SilverAsh](SilverAsh/Spine/) | [银灰](https://prts.wiki/w/%E9%93%B6%E7%81%B0) | `char_172_svrash` |
| [W](W/Spine/) | [W](https://prts.wiki/w/W) | `char_113_cqbw` |
| [Lappland](Lappland/Spine/Front/) | [拉普兰德（战斗正面）](https://prts.wiki/w/拉普兰德) | `char_140_whitew` |
| [OriginiumSlug](OriginiumSlug/Spine/) | [源石虫](https://prts.wiki/w/%E6%BA%90%E7%9F%B3%E8%99%AB) | `enemy_1007_slime` |
| [OriginiumSlugAlpha](OriginiumSlugAlpha/Spine/) | [源石虫·α](https://prts.wiki/w/%E6%BA%90%E7%9F%B3%E8%99%AB%C2%B7%CE%B1) | `enemy_1007_slime_2` |
| [Soldier](Soldier/Spine/) | [士兵](https://prts.wiki/w/%E5%A3%AB%E5%85%B5) | `enemy_1002_nsabr` |
| [Hound](Hound/Spine/) | [猎狗](https://prts.wiki/w/%E7%8C%8E%E7%8B%97) | `enemy_1000_gopro` |
| [HoundPro](HoundPro/Spine/) | [猎狗pro](https://prts.wiki/w/%E7%8C%8E%E7%8B%97pro) | `enemy_1000_gopro_2` |
| [InfusedOriginiumSlug](InfusedOriginiumSlug/Spine/) | [高能源石虫](https://prts.wiki/w/%E9%AB%98%E8%83%BD%E6%BA%90%E7%9F%B3%E8%99%AB) | `enemy_1021_bslime` |
| [GlacialOriginiumSlug](GlacialOriginiumSlug/Spine/) | [冰爆源石虫](https://prts.wiki/w/%E5%86%B0%E7%88%86%E6%BA%90%E7%9F%B3%E8%99%AB) | `enemy_1067_snslime` |
| [AcidOriginiumSlug](AcidOriginiumSlug/Spine/) | [酸液源石虫](https://prts.wiki/w/%E9%85%B8%E6%B6%B2%E6%BA%90%E7%9F%B3%E8%99%AB) | `enemy_1004_mslime` |
| [Crossbowman](Crossbowman/Spine/) | [弩手](https://prts.wiki/w/%E5%BC%A9%E6%89%8B) | `enemy_1003_ncbow` |
| [CasterLeader](CasterLeader/Spine/) | [术师组长](https://prts.wiki/w/%E6%9C%AF%E5%B8%88%E7%BB%84%E9%95%BF) | `enemy_1011_wizard_2` |
| [HeavyDefender](HeavyDefender/Spine/) | [重装防御者](https://prts.wiki/w/%E9%87%8D%E8%A3%85%E9%98%B2%E5%BE%A1%E8%80%85) | `enemy_1006_shield` |
| [DefenseCrusher](DefenseCrusher/Spine/) | [粉碎攻坚手](https://prts.wiki/w/%E7%B2%89%E7%A2%8E%E6%94%BB%E5%9D%9A%E6%89%8B) | `enemy_1045_hammer` |
| [GuerrillaShieldguard](GuerrillaShieldguard/Spine/) | [游击队盾卫](https://prts.wiki/w/%E6%B8%B8%E5%87%BB%E9%98%9F%E7%9B%BE%E5%8D%AB) | `enemy_1081_sotisd` |
| [SarkazLancer](SarkazLancer/Spine/) | [萨卡兹穿刺手](https://prts.wiki/w/%E8%90%A8%E5%8D%A1%E5%85%B9%E7%A9%BF%E5%88%BA%E6%89%8B) | `enemy_1072_dlancer` |
| [Crownslayer](Crownslayer/Spine/) | [弑君者](https://prts.wiki/w/%E5%BC%91%E5%90%9B%E8%80%85%28%E6%95%8C%E6%96%B9%29) | `enemy_1502_crowns` |
| [FrostNova](FrostNova/Spine/) | [霜星](https://prts.wiki/w/%E9%9C%9C%E6%98%9F) | `enemy_1505_frstar` |
| [Patriot](Patriot/Spine/) | [爱国者](https://prts.wiki/w/%E7%88%B1%E5%9B%BD%E8%80%85) | `enemy_1506_patrt` |

90 秒切片使用干员塔露拉的默认正面战斗模型 `Talulah/Spine/Front/char_4247_oxi`。

| 路径 | 内容 |
| --- | --- |
| `AssetsSource/Characters/<CharacterId>/Spine/` | 角色的 Spine 源资产。同一套导出的骨骼（`.skel`）、图集描述（`.atlas`）和贴图（`.png`）放在一起，保留原文件名。 |
| `AssetsSource/Characters/<CharacterId>/Baked/` | 烘焙动作时创建，保存待导入 UE 的序列帧图集、帧率、帧范围与脚底锚点。 |
| `LEAK/Content/Characters/<CharacterId>/` | 导入角色时创建，同一角色生成的 UE 资产放在一起。 |

塔露拉先验证待机、移动、攻击、死亡四个动作。资产命名使用 `T_Talulah_<Action>`（贴图）、`DA_Talulah_AnimationSet`（动画集）和 `MI_Talulah_Sprite`（材质实例）。动画集负责将统一动作名映射到实际素材的动画名或帧范围，战斗逻辑使用统一动作名。四个动作统一使用脚底锚点，以便检查切换动作时的跳位。

## 在 90 秒切片中使用塔露拉

编译 `LEAKEditor` 后打开工程，编辑器启动脚本会把[干员正面战斗骨骼](Talulah/Spine/Front/char_4247_oxi.skel)、同名图集和贴图导入并保存到 `/Game/Characters/Talulah/Front`。

进入 **Play** 后，塔露拉待机时循环播放 `Idle`，挥剑使用 `Attack`，倒下使用 `Die`。正面战斗骨骼只提供站姿，行走时按移动距离给持剑姿态叠加轻微起伏。

## 在 90 秒切片中使用源石虫

源石虫直接使用 [enemy_1007_slime.skel](OriginiumSlug/Spine/enemy_1007_slime.skel) 的 `Move_Loop` 和 `Die`。两段动作使用同一个骨骼原点。

编译 `LEAKEditor` 后打开工程。首次启动时，[编辑器脚本](../../LEAK/Content/Python/init_unreal.py) 会通过 Spine 插件将骨骼、同名图集和贴图导入并保存到 `/Game/Characters/OriginiumSlug`。进入 Play，左右穿过虫群检查转向，后退挥剑检查脚底和击杀位置。选卡时，爬行与死亡动作都应暂停。
