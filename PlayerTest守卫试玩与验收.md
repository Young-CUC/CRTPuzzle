# PlayerTest 持枪守卫

## 试玩

打开 `/Game/Maps/PlayerTest`，点击 Play。沿用关卡原有的 `BP_PlayerCharacter`、玩家输入、跟随相机和手枪拾取物。在 World Outliner 展开 **Guard Test**，可定位出生点与守卫之间的 L 形掩体、墙北侧缺口、三个巡逻点和导航体积。

1. 在墙后等守卫转身。守卫使用与玩家相同的 Kenney 角色，双手持枪的朝向指向视野正前方。从背面过缺口可以避开注意。
2. 在守卫前方短暂探头。头顶的 **?**、黄色条和百分比表示怀疑值，迅速再探头会从保留值继续增长。
3. 持续暴露至 **!**。守卫只会对视野内且在射程内的玩家开火。细黄线跟踪，粗红线锁定。红线出现后横移可避开这一枪。躲到掩体后或离开视野时，瞄准线应立即消失。持续失去视野约 0.8 秒后，守卫会前往最后看见玩家的位置搜索。站定时每枪扣 20 HP。在 PIE 的 Outliner 中选择实际受控玩家，查看 **GuardTestHealth → Health**。
4. 回到全高墙后，从另一端绕走。失去视线 0.8 秒后，守卫显示 **SEARCH**，走向最后目击点，左右张望 3 秒，再回原路线。开启守卫实例的 **Debug** 可显示记忆点、状态和命中日志。
5. 在 PIE 中选中守卫实例，点击 **Debug Kill** 可中断其瞄准。重新 Play 会恢复初始生命和路线。

## 摆放第二名守卫

从 Content Browser 的 **BluePrint → RangedGuard** 拖入 **BP_RangedGuard**。在可行走地面放好 Target Point，选中守卫，在 **Details → Guard → Patrol → Patrol Points** 按访问顺序添加数组项，用吸管逐项指定。空数组在出生位置值守，单点路线抵达后值守。复制实例后可重新指定整条路线。每个实例各自保存怀疑、目标下标、目击点和攻击阶段。

在新地图中用 **Nav Mesh Bounds Volume** 包住出生位置、所有目标点和绕墙路径，执行 **Build → Build Paths**。按 **P** 检查连通的绿色区域。掩体应阻挡 Pawn 和 Visibility。守卫蓝图默认使用新控制器，Auto Possess AI 为 Placed in World or Spawned。

## 资产与调参

| 位置 | 职责 |
|---|---|
| `/Game/BluePrint/RangedGuard/BP_RangedGuard` | 独立 Character 蓝图。枪口 Muzzle、可见的朝向、状态显示、预告与命中表现、实例参数 |
| `/Game/BluePrint/RangedGuard/BP_RangedGuardController` | 独立 AIController 蓝图。Guard Perception 组件的 AI Sight 配置默认感知半角 45°、视距 1200 cm、丢失视距 1400 cm |
| `Source/TopDownPrototype/RangedGuard.h` 与 `RangedGuard.cpp` | 两个蓝图的原生父类。OnPossess 初始化，Sensed 接收 AI Sight，Tick 复核视角及遮挡，ChangeGuardState 管理转换，OnMoveCompleted 核对请求，Attack 处理单发，ShotFeedback 显示反馈 |
| `Source/TopDownPrototype/TopDownPrototype.Build.cs` | 现有游戏模块引入 AI 与导航依赖 |
| `Content/Maps/PlayerTest.umap` | 一名新守卫、Patrol A/B/C、两段 L 形墙、缺口另一侧的墙、导航体积及已构建的 Recast 导航 |

按 E 拾取手枪后，每次点击左键会沿枪管方向开一枪。玩家和持枪守卫各有独立的 GuardTestHealth，默认 100 HP。子弹取枪口射线的首个阻挡表面，默认每枪扣 20 HP；墙面可以挡住射击。扣血时屏幕和 Output Log 会显示「玩家生命值降低」或「敌人生命值降低」及剩余值。

双方共用 `/Game/VFX/Niagara/NS_Shoot` 枪口特效。激光使用 `NS_Laser_Pistol`（派生自 `NS_Laser`），按 Timeline 进度从枪口插值到命中点，空枪飞到射程末端。守卫的黄色跟踪线和红色锁定线由 `NS_Beam_Aim_Pistol` 发出，起点固定在右手手枪的枪口。玩家和守卫开枪后双手随枪上抬再回落，连续点射会从当前角度再次上抬。玩家的后坐力幅度（Recoil Pitch）、伤害与射程均可在 PlayerActionComponent 的 Pistol 分类中调整。

| 新守卫实例的 Details 分类 | 默认值 |
|---|---|
| Guard → Movement | Patrol Speed 240 cm/s，Search Speed 350 cm/s，Combat Move Speed（绕圈线速度）150 cm/s，Arrival Radius 60 cm，Patrol Wait 1 s，Search Timeout 6 s，Look Duration 3 s |
| Guard → Animation | Run Reference Speed 353 cm/s。守卫持枪跑步的播放倍率等于当前水平速度除以该值。Recoil Pitch 默认 14°，开枪后约 0.05 秒达到峰值，约 0.22 秒回正。|
| Guard → Recognition | Suspicion Gain 60 点/s，Suspicion Decay 30 点/s，Memory Hold 0.5 s，Search Delay 0.8 s |
| Guard → Attack | Tracking Time 0.8 s，Lock Time 0.4 s，Cooldown 1.5 s，Cooldown Variation 0.2 s，Shot Range 1600 cm，Shot Damage 20 HP |
| Vitals | 守卫默认 100 HP；玩家测试生命也从 100 HP 开始 |

每次开枪后独立抽取 1.3～1.7 秒冷却。守卫以开枪时玩家的位置为圆心，以当时双方的水平距离为半径，以 150 cm/s 沿弧线侧移。优先选择远离玩家前进方向的一侧，玩家站定时参考其面朝方向。圆心在这一轮保持固定，守卫的身体持续朝向当前可见的玩家，步频按实际水平速度调整。前方遇到障碍或导航边缘时会尝试反向绕行，两侧都受阻时停步等候。冷却结束且仍能看到玩家时，守卫站定后重新跟踪至少 0.8 秒，枪口对准后锁定 0.4 秒再射击。

## UE 5.8 PIE 验收

| 项目 | 结果 | 观察 |
|---|---|---|
| T01 正背面与首枪 | 通过 | 背面维持 Patrol。正面从 Suspicious 到 Combat 用时 1.667 秒，再过 1.200 秒首枪扣血。 |
| T02 累积暴露 | 通过 | 露头 0.8 秒采到 46 点，躲 0.4 秒仍为 46，重现后 1 秒内确认。另一次露头后躲 2.2 秒回到 Patrol、怀疑归零。 |
| T03 单发与横移 | 通过 | 站定血量 100 → 80 → 60。另一次锁定后横移，保持 Combat 且血量 60 → 60。 |
| T04 退墙与重现 | 通过 | 墙后 0.25 秒时预告线已隐藏，仍为 Combat。重新出现 0.95 秒后仍未扣血。 |
| T05 搜索 | 通过 | 退墙后约 0.82 秒进入 Search，记忆点位移 0 cm。守卫移动约 340 cm，张望后回 Patrol；搜索中重现可直接返回 Combat。 |
| T06 边界路线 | 通过 | 空路线守卫站定且能识别玩家。单点守卫抵达后值守。将目击点放在导航边界外的 X=3150 cm，守卫原地进入 Search，随后归队。 |
| T07 状态中断 | 通过 | 巡逻实走 A → B → C → A；回到 A 等待时进入战斗，旧等待结束后实测速度仍为 0。搜索移动中重现切回 Combat。锁定中杀死守卫，血量归零、线消失、玩家血量保持 60。锁定中杀死玩家，守卫解除战斗并收线。 |
| T08 实例与重开 | 通过 | 甲战斗期间，乙保持 Patrol、怀疑 0、生命 100。重新 PIE 后玩家初始生命 100，仍由原玩家控制器接管 BP_PlayerCharacter。 |
| T09 枪口被挡 | 通过 | 眼睛能看见玩家；将枪口移到墙另一侧，首个命中为 StaticMeshActor_1，玩家血量 60 → 60。 |
| T10 可躲性 | 通过（机械与画面验证） | 关闭 Debug 后，向实际玩家角色施加正常移动输入，横移约 137 cm，成功躲过已锁定的一枪。另一次有渲染的 PIE 截图可见粗红线。真人首次游玩的可理解性尚未评估。 |

本机实测记录在 `Saved/Logs/GuardCombatAcceptance.log`、`Saved/Logs/GuardPIE.log`，锁定画面在 `Saved/Screenshots/WindowsEditor/GuardLocked00000.png`。

## PlayerTest 原地转身与上身瞄准（2026-11-30）

打开 `/Game/Maps/PlayerTest` 点 Play。关卡原有的 `BP_RangedGuard` 实例通过其原生父类获得新行为。下表记录本次改动，前面的 T01～T10 是改动前的战斗基线。

### 在关卡里复现

- **R02 小角度观察**。在平地放一名巡逻点为空的守卫，面朝 +X。从正前方进入视野，然后移到身体右前约 30°。例如守卫相对坐标为原点时，玩家可站在 (350, 202) cm。枪和肩线应向右，脚尖保持朝 +X。开启实例的 **Guard → Debug**，蓝箭头是身体，绿箭头是实际观察方向，黄箭头是目标方向，青线是感知边界。与改动前的相同摆位对照，原来的 `Face` 在一帧内同时改写角色和控制器的 Yaw。直接把玩家放在 90° 处会超出初始视野。
- **R03 左右换脚**。将守卫的 Patrol Points 临时设为 A、B 两点。在 B 观察它掉头，控制台输入 `slomo 0.25` 慢看脚掌与地面格线，结束输入 `slomo 1`。要单独观察指定侧，可在 Content Browser 打开下列左、右片段，或在独立测试会话中对站稳的守卫逐帧调用 `Update Look`，目标世界 Yaw 为初始 Yaw ±90°、Threshold 为 60、Dt 为帧间隔、Allow Step 开、Align 关。PIE 固定角测试先解除接管，再驱动此入口。
- **R08 躲开锁定射击**。从 L 形掩体探头直到出现细黄线。粗红线亮起后沿垂直于线的方向横移，观察红线方向以及玩家 GuardTestHealth。再试一次，在红线亮起时退回全高墙后，线应消失，生命保持原值。

### 转角、骨架与资产

| 实际位置 | 本次用途 |
|---|---|
| `Content/Character/KenneyCharacter/Animations/A_Kenney_Pistol_TurnRight90.uasset` | 新右转，右脚先抬、左脚先支撑，后半段交换 |
| `Content/Character/KenneyCharacter/Animations/A_Kenney_Pistol_TurnLeft90.uasset` | 新左转，左脚先抬、右脚先支撑，双手保持原有持枪姿势 |
| `Source/TopDownPrototype/RangedGuard.h`、`Source/TopDownPrototype/RangedGuard.cpp` | 角色持有本次转步方向、实例编号、累计进度和角度。控制器沿用 Patrol、Suspicious、Combat、Search，管理观察意图、巡逻与攻击许可 |
| `Source/TopDownPrototype/PlayerLocomotionAnimInstance.cpp` | 复用守卫当前的原生动画实例。在原有 DefaultSlot 的源姿势处采样全身转步，在 Spine 施加绕组件竖轴的偏转。双手、持枪和头部跟随，腿沿用下身姿势 |

盘点项目动画、安装的 UE 5.8 模板及本机 Quaternius 动画库后，没有找到可用于这名守卫的左右原地换脚片段。两段新动画均从 `/Game/Character/KenneyCharacter/Animations/A_Kenney_Pistol_Idle` 的双手持枪姿势派生，源、目标均为 `/Game/Character/KenneyCharacter/SK_KenneyCharacter_Skeleton`。左右腿分别在同一骨架上烘焙，保留原姿势的持枪手。已有 `/Game/Character/KenneyCharacter/Retargeting/RTG_Quaternius_To_Kenney` 用于跨骨架素材，本次无需重定向。网格相对胶囊的 Yaw 为 −90°。实测持枪中立姿势的枪管局部 −Y 轴相对身体偏右约 3.67°，动画层已校准。

采用任务书的 **B 路线**。每段 33 个采样姿势，时长 1.067 s，关闭根运动和循环。角色按片段时间读取累计曲线 `TurnProgress`，用与上一帧的差值转动 Actor；动画实例按同一时间采样。需要小角度对齐搜索中心时按本步角度缩小腿部姿势幅度。自然结束后脚保持新朝向，中断时保留已完成角度。移动中由 CharacterMovement 沿路径控制 Yaw，站定观察和射击锁定保持脚尖方向，只有换脚时由 Character 写入身体转角。

**UE 压缩动画采样**。两段根骨水平位移和 Yaw 变化均为 0。按关卡比例 0.46 还原世界坐标，90° 右转支撑脚最大偏移 0.1233 cm，左转 0.1254 cm。左右摆脚最高各约 7.81 cm。首尾恢复同一持枪姿势，两手相对网格的动画位置变化均小于 0.0001 cm。这里的脚掌数据来自压缩片段逐帧采样，运行时另在实际俯视镜头中检查。

### 实例调参

| Details 分类与字段 | 当前值与单位 |
|---|---|
| Guard → Turning → Upper Limit | 45°，上身限幅、搜索半幅和战斗换脚阈值 |
| Guard → Turning → Observe Threshold | 60°，普通观察换脚阈值 |
| Guard → Turning → Turn Delay | 0.15 s；误差回到范围内或换侧时重新计时 |
| Guard → Turning → Upper Degrees Per Second | 240°/s，上身跟踪速度 |
| Guard → Movement | 站定速度门限 5 cm/s、巡逻掉头判定大于 110° 是代码常量。折返等待使用 Patrol Wait（1 s）；普通拐角直接发下一段移动。搜索到点并对齐后使用 Look Duration（3 s） |
| Guard → Turning → Combat Step Duration | 战斗中每个 90° 转步默认 0.18 s，换脚前段快、落脚时减速 |
| Guard → Turning → Combat Aim Degrees Per Second | 战斗上身追瞄的速度上限为 1080°/s，接近目标时减速 |
| Guard → Attack | Tracking Time 0.8 s、Lock Time 0.4 s、随机冷却 1.3～1.7 s。冷却走位结束后亮黄线跟踪，枪口指向目标后亮红线。射程 1600 cm，单发伤害 20 HP |
| Guard → Recognition | 延续原值，怀疑增长 60 点/s、下降 30 点/s、记忆保持 0.5 s、丢失视线后 0.8 s 进入搜索 |

### 本次 UE 5.8 验收

Editor Development 模块构建成功。测试会话在内存中编译守卫与控制器蓝图，再在 PlayerTest 启动带渲染的 PIE。固定点、临时墙、附加守卫及测试路线均限于测试会话。

| 用例 | 结果 | 操作与实测 |
|---|---|---|
| R01 | 通过 | +179° 看向 −179°，上身只转 +2°。先看 +25°，再把玩家移至守卫的相同 XY、不同高度，目标 Yaw 保持 +25°。 |
| R02 | 通过 | 固定目标 ±30°、±45° 时身体均为 0°，实测枪管水平方向误差小于 0.002°。真实搜索覆盖 −45°～+45°，两端各停约 0.70 s，扫描采样约 2.98 s，身体转角和新增转步次数均为 0。 |
| R03 | 通过 | 在地面格线上右转 90° 再左转 90°，两次各播放一步，身体最终分别为 90.00°、0.00°。压缩片段支撑脚漂移见上。 |
| R04 | 通过 | 固定点在 59°、61° 间每 0.05 s 交替，未新增转步。正后方稳定目标连续完成两步。 |
| R05 | 通过 | 关卡实例临时走 A→B→C→B→A。B 为直角，出弯沿路径继续；C 折返时完成两步，换脚阶段采样的最大平面速度为 0 cm/s。 |
| R06 | 通过 | 搜索玩家放在身体右侧 70°，头肩转到 +45° 时，全高墙阻挡确认，记忆位置变化 0 cm。移开墙后，同一位置触发 Combat。 |
| R07 | 通过 | 目标在右 25° 时身体保持 0°；移至右 50° 后身体转至 90°，上身回指目标，完整预告后单发扣 20 HP。正面首枪在进入 Combat 后约 1.2 s 发出。 |
| R08 | 通过 | 锁定期间横移，亮线前后方向相同，玩家生命保持。另一次在锁定期间遮住视线，亮线取消，玩家生命保持。枪管水平轴决定跟踪线，锁定后亮线与命中检测取同一世界方向及当前枪口起点。 |
| R09 | 通过 | 解除接管、发出新的 MoveTo、死亡三种情况均立即结束转步，保留当帧角度。两名守卫同时收到相反请求，各自抵达 +90°、−90°，标记均释放。 |
| R10 | 通过 | 按实际游戏帧间隔驱动，同一正后方目标在正常运行和限至约 10 fps 时均为两步，累计角度为 180°。关闭调试，用关卡实际相机检查只转上身和换脚中段。 |

本机可核对 `Saved/Logs/GuardTurnPIE.log`（主用例）、`Saved/Logs/GuardTurnScanPIE.log`（完整扫描、双守卫）、`Saved/Logs/TurnInspect.log`（压缩资产及实例参数）和 `Saved/Logs/GuardTurnSideBuild.log`（编译）。截图位于 `Saved/Screenshots/WindowsEditor/TurnLook30*.png` 与 `TurnStep90*.png`。运行前已打开工程的编辑器可能仍加载旧模块，重新打开工程后可使用本次构建。
