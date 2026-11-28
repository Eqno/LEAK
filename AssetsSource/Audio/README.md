# 作战音效

以下 WAV 均直接取自 PRTS 的《明日方舟》资源服务器，文件名对应工程里的播放事件。原游戏事件与文件的对应关系见 [PRTS 音频索引](https://torappu.prts.wiki/gamedata/latest/excel/audio_data.json)。

| 游戏事件 | 工程文件 | PRTS 原文件 |
| --- | --- | --- |
| 塔露拉出场 | `Deploy.wav` | [b_char_xtlfgbrn](https://torappu.prts.wiki/assets/audio/battle/b_char/b_char_xtlfgbrn.wav) |
| 长剑挥斩 | `SwordSwing.wav` | [p_atk_xtlfgbw_n](https://torappu.prts.wiki/assets/audio/player/p_atk/p_atk_xtlfgbw_n.wav) |
| 长剑命中 | `SwordHit.wav` | [p_imp_xtlfgbw_n](https://torappu.prts.wiki/assets/audio/player/p_imp/p_imp_xtlfgbw_n.wav) |
| 日冕重烈启动 | `SkillCast.wav` | [p_skill_xtlfgbw_s](https://torappu.prts.wiki/assets/audio/player/p_skill/p_skill_xtlfgbw_s.wav) |
| 热浪发射 | `FireWave.wav` | [p_atk_xtlfgbwfb_s](https://torappu.prts.wiki/assets/audio/player/p_atk/p_atk_xtlfgbwfb_s.wav) |
| 热浪命中、活性源石引爆 | `FireImpact.wav` | [p_imp_xtlfgbwfb_s](https://torappu.prts.wiki/assets/audio/player/p_imp/p_imp_xtlfgbwfb_s.wav) |
| 源石祭坛脉冲 | `AltarPulse.wav` | [a_bat_volcano](https://torappu.prts.wiki/assets/audio/ambience/a_bat/a_bat_volcano.wav) |
| 弩炮发射 | `BallistaFire.wav` | [e_atk_faustcrossbow_n](https://torappu.prts.wiki/assets/audio/enemy/e_atk/e_atk_faustcrossbow_n.wav) |
| 弩矢命中 | `BallistaHit.wav` | [e_imp_faust_n](https://torappu.prts.wiki/assets/audio/enemy/e_imp/e_imp_faust_n.wav) |
| 干员受到接触攻击 | `ContactHit.wav` | [e_atk_slime_h](https://torappu.prts.wiki/assets/audio/enemy/e_atk/e_atk_slime_h.wav) |
| 敌人倒下 | `EnemyDeath.wav` | [b_enemy_dead_n](https://torappu.prts.wiki/assets/audio/battle/b_enemy/b_enemy_dead_n.wav) |
| 拾取作战记录 | `RecordPickup.wav` | [g_ui_getexperience](https://torappu.prts.wiki/assets/audio/general/g_ui/g_ui_getexperience.wav) |
| 升级选卡 | `Supply.wav` | [g_ui_levelup_start](https://torappu.prts.wiki/assets/audio/general/g_ui/g_ui_levelup_start.wav) |
| 打开补给箱 | `Chest.wav` | [g_ui_ropentreasure](https://torappu.prts.wiki/assets/audio/general/g_ui/g_ui_ropentreasure.wav) |
| 确认战备选择 | `Confirm.wav` | [g_ui_confirm](https://torappu.prts.wiki/assets/audio/general/g_ui/g_ui_confirm.wav) |
| 作战胜利 | `Victory.wav` | [b_ui_rlbattle_win](https://torappu.prts.wiki/assets/audio/battle/b_ui/b_ui_rlbattle_win.wav) |
| 作战失败 | `Defeat.wav` | [b_ui_rlbattle_lose](https://torappu.prts.wiki/assets/audio/battle/b_ui/b_ui_rlbattle_lose.wav) |

## 背景音乐

`Music/` 保留每首原曲的一次性前奏和循环段。曲名和事件来自 [PRTS 游戏音频索引](https://torappu.prts.wiki/gamedata/latest/excel/audio_data.json)。

| 播放位置 | 曲名 | 原作事件 | WAV 来源 |
| --- | --- | --- | --- |
| 主界面 | 银凇止境 | `sys.ON_ROGUELIKE_LOADED.rogue_3` | [前奏](https://torappu.prts.wiki/assets/audio/music/rogue_3/m_sys_rouge3_theme1_intro.wav) · [循环](https://torappu.prts.wiki/assets/audio/music/rogue_3/m_sys_rouge3_theme1_loop.wav) |
| 萨米雪林 | 猎食 | `battle.ON_GAME_READY.rl3normal1` | [前奏](https://torappu.prts.wiki/assets/audio/music/rogue_3/m_bat_rouge3_1_intro.wav) · [循环](https://torappu.prts.wiki/assets/audio/music/rogue_3/m_bat_rouge3_1_loop.wav) |
| 界园 | 枕景 | `battle.ON_GAME_READY.rl5normal1` | [前奏](https://torappu.prts.wiki/assets/audio/music/rogue_5/m_bat_rouge5_1_intro.wav) · [循环](https://torappu.prts.wiki/assets/audio/music/rogue_5/m_bat_rouge5_1_loop.wav) |
| 黑流树海 | 树海晕动症 | `battle.ON_GAME_READY.rl6normal1` | [前奏](https://torappu.prts.wiki/assets/audio/music/rogue_6/m_bat_rouge6_1_intro.wav) · [循环](https://torappu.prts.wiki/assets/audio/music/rogue_6/m_bat_rouge6_1_loop.wav) |
