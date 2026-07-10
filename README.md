# ⬡ Nebula OS

**Nebula OS** — операционная система на базе Linux (Debian 12 «bookworm»)
с собственной рабочей средой **Nebula Desktop** и собственным набором
приложений «из коробки».

![Nebula OS wallpaper](de/data/wallpapers/nebula-default.png)

## Что внутри

### Nebula Desktop — собственная рабочая среда

| Компонент | Файл | Описание |
|---|---|---|
| `nebula-wm` | `de/wm/nebula-wm.c` | Собственный оконный менеджер на C (Xlib): рамки окон с заголовками, перемещение/изменение размера, Alt+Tab, разворачивание, сворачивание, EWMH |
| `nebula-panel` | `de/bin/nebula-panel` | Панель: кнопка «Приложения», таскбар открытых окон, часы, меню питания |
| `nebula-launcher` | `de/bin/nebula-launcher` | Полноэкранное меню приложений с поиском |
| `nebula-settings` | `de/bin/nebula-settings` | Настройки: обои, тёмная/светлая тема, сведения о системе |
| `nebula-session` | `de/bin/nebula-session` | Запуск сеанса (LightDM → Nebula) |

### Набор приложений Nebula

| Приложение | Описание |
|---|---|
| `nebula-files` | Файловый менеджер: боковая панель мест, корзина, создание папок, переименование |
| `nebula-edit` | Текстовый редактор с подсветкой синтаксиса (GtkSourceView) и поиском |
| `nebula-term` | Эмулятор терминала (VTE): вкладки, фирменная цветовая схема |
| `nebula-calc` | Калькулятор с безопасным разбором выражений |
| `nebula-image` | Просмотрщик изображений с листанием каталога |

Плюс предустановленные Firefox ESR, NetworkManager, PulseAudio и базовые
утилиты.

## Сборка загрузочного ISO

Нужен Docker (на любой ОС) **или** Debian/Ubuntu с пакетом `live-build`.

```sh
# через Docker (рекомендуется)
./build.sh

# либо напрямую на Debian/Ubuntu
sudo apt install live-build
sudo ./build.sh --native
```

Результат: `dist/nebula-os-1.0-amd64.iso` — гибридный образ, годится
и для записи на флешку (`dd`), и для DVD. Проверка в QEMU:

```sh
qemu-system-x86_64 -m 2048 -enable-kvm -cdrom dist/nebula-os-1.0-amd64.iso
```

Живая система загружается сразу в Nebula Desktop (пользователь `nebula`,
вход автоматический); установка на диск — через встроенный
Debian Installer в меню загрузки. Также ISO можно собрать вручную через
GitHub Actions (workflow «Build Nebula OS ISO»).

## Установка Nebula Desktop на существующий Debian/Ubuntu

Рабочую среду можно поставить и без пересборки всей ОС:

```sh
sudo apt install gcc make libx11-dev
./packaging/make-deb.sh
sudo apt install ./dist/nebula-desktop_1.0.0_amd64.deb
```

После этого на экране входа появится сеанс «Nebula».

## Горячие клавиши

| Клавиши | Действие |
|---|---|
| `Super+Space` / `Super+D` | Меню приложений |
| `Super+Enter`, `Ctrl+Alt+T` | Терминал |
| `Super+E` | Файловый менеджер |
| `Alt+Tab` | Переключение окон |
| `Super+M`, двойной клик по заголовку | Развернуть/восстановить окно |
| `Alt+F4` / `Super+Q` | Закрыть окно |
| `Alt` + перетаскивание ЛКМ/ПКМ | Переместить / изменить размер окна |

## Структура репозитория

```
de/            рабочая среда Nebula (WM, панель, лаунчер, настройки, данные)
apps/          набор приложений Nebula
iso/           конфигурация live-build (Debian bookworm)
packaging/     сборка deb-пакета nebula-desktop
assets/        генератор фирменных обоев
build.sh       сборка загрузочного ISO
Makefile       сборка и установка среды и приложений
```

## Лицензия

Код проекта распространяется свободно; базовая система — Debian GNU/Linux.
