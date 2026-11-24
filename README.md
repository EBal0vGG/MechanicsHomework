# Основы механики в Unreal Engine

Проект на **Unreal Engine 5.8.3**: стандартный Third Person Template расширен
спринтом, взаимодействием через делегат и выносливостью на C++.

## ДЗ №1. Third Person Template

- `AMechanicsCharacter` наследуется от `ACharacter`; `BP_ThirdPersonCharacter`
  использует его как родительский класс. Движение, камера и прыжки шаблона сохранены.
- `IA_Sprint` и `IA_Interact` добавлены в `IMC_Default`. Обработчики связаны
  через Enhanced Input `BindAction` в `SetupPlayerInputComponent`.
- На E C++ вызывает `Dynamic Multicast Delegate`. Подписчик в Blueprint
  выводит `Interaction triggered!` через `Print String` один раз за нажатие.
- Спринт увеличивает `MaxWalkSpeed` с 600 до 1080 см/с. При отпускании Shift
  возвращается обычная скорость. `bIsSprinting` доступен как `BlueprintReadOnly`.
- `ABP_Unarmed` читает `bIsSprinting`. В машине `Locomotion` добавлено состояние
  `Sprint` со стандартной анимацией `MF_Unarmed_Jog_Fwd` и переходами по флагу.
  Переходы прыжка и падения сохранены.
- Бонус: выносливость на C++ уменьшается в `Tick` со скоростью 25 единиц/с.
  При нуле спринт прекращается даже при удержании Shift. После отпускания Shift
  выносливость восстанавливается на 20 единиц/с до 100. Значение видно на экране.

## Управление

| Клавиша | Действие |
| --- | --- |
| W, A, S, D | Движение |
| Мышь | Поворот камеры |
| Space | Прыжок |
| Левый Shift, удерживать | Спринт |
| E | Сообщение `Interaction triggered!` и отход NPC поблизости |

## Запуск

1. Установите Unreal Engine 5.8.3 и инструменты сборки C++. На macOS проект
   проверен с Xcode 26.1.1 и Metal Toolchain.
2. Откройте `MechanicsHomework.uproject` и разрешите сборку модулей, если редактор
   её предложит.
3. Откройте карту `/Game/ThirdPerson/Lvl_ThirdPerson` и нажмите **Play**.
   Щёлкните внутри игрового окна для управления. **Esc** завершает игру в редакторе.

Основной код: [MechanicsCharacter.h](Source/MechanicsHomework/Public/MechanicsCharacter.h)
и [MechanicsCharacter.cpp](Source/MechanicsHomework/Private/MechanicsCharacter.cpp).
Персонаж: `/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter`.
Animation Blueprint: `/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed`.

В Git включены исходники, конфигурация и ресурсы. Папки `Binaries`,
`DerivedDataCache`, `Intermediate` и `Saved` исключены через `.gitignore`.

## ДЗ №2. Behavior Trees и PCG

- При запуске `Lvl_ThirdPerson` граф PCG размещает кубы и цилиндры из шаблона
  по четырём сторонам арены. Граф смещает точки сеток, проецирует их на пол и
  генерирует экземпляры с коллизией. Центральная площадка и угловые рампы
  остаются свободными. `NavMeshBoundsVolume` покрывает арену,
  а динамический Recast NavMesh учитывает сгенерированные препятствия.
- `AMechanicsAIController` запускает Behavior Tree с Blackboard для
  `AMechanicsAICharacter`. Приоритет веток дерева — отход, преследование, патруль.
  NPC выбирает случайные достижимые точки в пределах 11 м от места появления.
  Когда игрок подходит на расстояние 9,5 м, NPC прерывает патруль и бежит к нему. Когда
  расстояние превышает 13,5 м, NPC снова патрулирует.
- **Дополнительное поведение.** Нажмите **E** в пределах 6,5 м от NPC. Делегат
  взаимодействия из ДЗ №1 записывает в Blackboard позицию игрока в момент
  нажатия. Кастомный узел `BTTask_MechanicsMoveGoal` проецирует возможные цели
  отхода на NavMesh и проверяет пути к ним. Он предпочитает маршрут, который
  увеличивает дистанцию до источника, короче по NavMesh и меньше сближается
  с источником по дороге. После трёх секунд NPC снова преследует игрока,
  если видит его, или возвращается к патрулю.

В **Play** ищите NPC между полосами препятствий. Его стартовая точка на карте —
`X=1100, Y=-1000`. Дождитесь патруля, подойдите к NPC и нажмите **E**. Чтобы
проверить потерю цели, после окончания отхода снова приблизьтесь к NPC и
оторвитесь от него спринтом.
