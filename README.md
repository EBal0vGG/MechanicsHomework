# Домашнее задание №1 — Third Person Template

Проект на **Unreal Engine 5.8.3**: стандартный Third Person Template расширен
спринтом, взаимодействием через делегат и выносливостью на C++.

## Что реализовано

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
| E | Сообщение `Interaction triggered!` |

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
