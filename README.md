# kern

Минимальное 32-битное i386-ядро с Linux-like интерфейсом: планировщик, userspace, системные вызовы, VFS, драйверы, IPC и shell.

## Структура проекта

```text
.
├── boot.s                         # точка входа, GDT/IDT/TSS, IRQ и переходы
├── kernel.c                       # инициализация ядра, syscall и процессы
├── linker.ld                      # linker script ядра
├── Makefile                       # сборка ядра, userspace и ISO
│
├── drivers/                       # драйверы и их registry
│   ├── driver.c                   # Driver API
│   ├── keyboard.c                 # клавиатура
│   ├── pic.c                      # контроллер прерываний PIC
│   └── timer.c                    # PIT и системные тики
├── tty/tty.c                      # виртуальные терминалы и VGA-вывод
├── mm/                            # управление памятью
│   ├── pmm.c                      # физические страницы
│   ├── vmm.c                      # paging и адресные пространства
│   └── heap.c                     # kernel heap
├── sched/                         # потоки и планировщик
│   ├── sched.c                    # round-robin, sleep и TCB
│   └── sched.s                    # сохранение и переключение контекста
├── fs/vfs.c                       # RAM VFS и inode-подобные узлы
├── ipc/ipc.c                      # очередь сообщений между процессами
│
├── include/                       # заголовки подсистем ядра
├── user/                          # userspace-программа
│   ├── user.c                     # entry point shell/service
│   ├── link.ld                    # адрес загрузки userspace
│   └── commands/                  # отдельный файл для каждой команды
├── iso_root/boot/grub/grub.cfg    # конфигурация GRUB
└── README.md
```

## Основные возможности

- protected mode и Multiboot-загрузка через GRUB;
- paging, PMM, VMM и kernel heap;
- динамический IDT, PIC, PIT и обработчики исключений;
- stack trace для breakpoint и ошибок ядра;
- round-robin scheduler, kernel threads и passive sleep;
- виртуальные терминалы, ввод с клавиатуры и VGA-курсор;
- ring 3 processes, TSS и раздельные адресные пространства;
- системные вызовы `read`, `write`, `open`, `close`, `stat`, `getdents`, `sleep`, IPC;
- VFS: каталоги, файлы, драйверы, process/info-узлы и уникальные ID;
- Driver API для регистрации и инициализации драйверов;
- IPC с фиксированной очередью сообщений.

## Загрузка и файловая система

GRUB загружает ядро и userspace-модуль:

```text
multiboot /boot/kern503.bin
module /boot/user.bin user.bin
```

При старте модуль монтируется в RAM VFS как read-only файл:

```text
/boot/user.bin
```

Начальное дерево файловой системы:

```text
/
├── boot/user.bin
├── dev/tty
└── proc/
    ├── 1/status
    ├── 2/status
    └── meminfo
```

Текущая VFS не является постоянной дисковой файловой системой: её содержимое создаётся при загрузке и исчезает после перезагрузки.

## Shell-команды

```text
help                 список команд
ls [path]            содержимое каталога
ls -R [path]         рекурсивное содержимое каталога
cd [path]            смена текущего каталога
pwd                  текущий каталог
cat <file>           чтение файла
echo <text>          вывод текста
ps                   информация о процессах
clear                очистка терминала
clean                alias команды clear
```

Пример:

```text
$ ls -R
$ cd /boot
$ ls
$ cat /proc/1/status
$ clear
```

## Сборка и запуск

Нужны `gcc`, `ld`, `nasm`, `grub-mkrescue`, `xorriso` и `qemu-system-i386`.

```bash
# собрать kern503.bin и user.bin
make

# собрать загрузочный ISO
make iso

# запустить в QEMU
make run

# удалить generated-файлы
make clean
```

Ядро собирается в `iso_root/boot/kern503.bin`, userspace — в `iso_root/boot/user.bin`, итоговый образ — `os.iso`.

## Видео демонстрации

[Видео запуска и тестирования ядра в QEMU](https://drive.google.com/file/d/1UtOrUs_-3qUqYUtt_HpVBmAwBwfJfbPn/view?usp=sharing)
