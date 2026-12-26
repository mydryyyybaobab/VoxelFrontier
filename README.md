# VoxelFrontier

Нативная воксельная игра на выживание. Одиночный режим и кооператив, процедурные миры, биомы и деревни, строительство, добыча, крафт, торговля и исследование.

## Скачать — Native 1.3.2 (тестовая версия)

| Платформа | Файл |
| --- | --- |
| Windows x64 | [Скачать ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3.2/VoxelFrontier-Native-1.3.2-Windows-x64.zip) |
| Linux x64 | [Скачать ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3.2/VoxelFrontier-Native-1.3.2-Linux-x64.zip) |
| Android ARM64, Android 8+ | [Скачать APK](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3.2/VoxelFrontier-Native-1.3.2-Android-ARM64.apk) |
| Исходный код | [Скачать ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3.2/VoxelFrontier-Native-1.3.2-Source.zip) |
| Контрольные суммы | [SHA256SUMS.txt](versions/1.3.2/SHA256SUMS.txt) |

**Запуск:** распакуйте ZIP в отдельную папку, запустите `VoxelFrontier-Native.exe` (Windows) или `./VoxelFrontier-Native` (Linux). Linux: нужны SDL2, libcurl, libstdc++, glibc >= 2.38. Не запускайте игру от администратора или через sudo.

**Android:** APK имеет тестовую подпись, устанавливается отдельно от предыдущих версий. Не удаляйте старую игру: её миры не переносятся автоматически. Для тестов создайте новый мир; перед изменением существующих сейвов сделайте резервную копию.

**Состояние проверок:** Linux x64 — проверен запуск и создание/сохранение миров в тестовой среде. Windows и Android — сборка, проверка пакетов и структурные тесты; запуск на реальном устройстве пока не подтверждён. Пожалуйста, сообщайте устройство/ОС, версию, шаги воспроизведения и скриншот ошибки (без личных данных) в [Issues](https://github.com/mydryyyybaobab/VoxelFrontier/issues).

## Исходный код

[Открыть исходники Native 1.3.2](voxel-frontier-native/) · [Инструкции по сборке](voxel-frontier-native/README.md).

Полный исходник из опубликованного ZIP, включая C11/C++20, Rust, Java, тесты и зависимости. Архивы прежних версий остаются в `versions/`.

## О проекте

Общее ядро C++20/C11, интерфейс Windows C++, Linux Rust, Android Java/JNI. Для одиночной игры интернет не требуется. Для кооператива нужен собственный совместимый Go-хост; не публикуйте ключи комнат и личные сейвы.

Исходники содержат инструкции по сборке и тестам. Архивы распространяются под [AGPLv3](LICENSE), сторонние компоненты сохраняют свои лицензии; см. [NOTICE](NOTICE.md).


## Предыдущие сборки (для сравнения и воспроизведения багов)

Рекомендуется тестировать 1.3.2. Старые версии не обновляйте поверх существующей установки и не открывайте ими новые сейвы.

| Версия | Windows x64 | Linux x64 | Android ARM64 | Исходники | SHA256 |
| --- | --- | --- | --- | --- | --- | --- |
| 1.3.1 | [ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3.1/VoxelFrontier-Native-1.3.1-Windows-x64.zip) | [ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3.1/VoxelFrontier-Native-1.3.1-Linux-x64.zip) | [APK](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3.1/VoxelFrontier-Native-1.3.1-Android-ARM64.apk) | [ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3.1/VoxelFrontier-Native-1.3.1-Source.zip) | [SHA256](versions/1.3.1/SHA256SUMS.txt) |
| 1.3 | [ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3/VoxelFrontier-Native-1.3-Windows-x64.zip) | [ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3/VoxelFrontier-Native-1.3-Balance-Linux-Rust-x64.zip) | [APK](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3/VoxelFrontier-Native-1.3-Android-ARM64.apk) | [ZIP](https://github.com/mydryyyybaobab/VoxelFrontier/raw/refs/heads/main/versions/1.3/VoxelFrontier-Native-1.3-Source.zip) | [SHA256](versions/1.3/SHA256SUMS.txt) |

**Известные ограничения:** в Android 1.3 возникала ошибка открытия папки миров; в 1.3.1 возможна ошибка записи настроек. 1.3.2 содержит исправления и диагностические сообщения, но требуется проверка на реальных устройствах.
