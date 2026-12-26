# Повторная сверка деревень Native 1.2 / Go 1.0

Две независимые выборки естественных Crossroads: каждая содержит 8 биомов x 4 поворота. Генератор Go 1.0 (world Gen14) и C API реального нового мира (`vf_create_world`, `world_gen=2`) создали одинаковые полные чанки вокруг всех выбранных деревень. 1231 + 1218 = 2449 проверенных чанков, включая окружающий рельеф, дороги, крыши, дворы, огороды, воду и всё блоковое содержимое. Сохраняются исходные профессии, сделки и якоря. Произвольные координаты не подменяют генератор.

Для воспроизведения извлеки исходники Go-хоста 1.0 отдельно; скопируй `qa/village-runtime12-export_test.go` в корень Go-проекта под именем `village_runtime12_export_test.go`. Выполни `VF_VILLAGE12_FIX=/tmp/native12-villages go test -run TestExportNative12NaturalVillages -v` (не на существующем сейве). Полученные .txt/.bin — синтетические эталоны, их размер около 20 MB, они намеренно не входят в ZIP.

В исходниках Native собери C++20 ядро `sh build-core-linux.sh`. Компиляция проверки:

```
cc -D_POSIX_C_SOURCE=200809L -DVF_CPP_CORE -O3 -std=c11 -Wall -Wextra -Werror -ffp-contract=off -Ivendor/SDL2-2.30.12/include qa/village-runtime12-test.c net.c build/core-linux/vf-core.o -lstdc++ -pthread -l:libSDL2-2.0.so.0 -lcurl -lm -o /tmp/native12-village-check
work=$(mktemp -d)
mkdir "$work/shots"
SDL_VIDEODRIVER=dummy /tmp/native12-village-check /tmp/native12-villages.txt /tmp/native12-villages.bin "$work/world.txt" "$work/shots"
```

Сейвы проверки одноразовые в `work`; персональные миры не копируются и не меняются. Тестовые камеры сверху показывают результат штатного рендера ниже слоя облаков. Старый вспомогательный тест `vf_open_seed()` использовал предыдущий world_gen=1; визуальные тесты отныне создают мир тем же методом, что обычный интерфейс. Не требуется и не предусмотрено переписывать уже существующие регионы старых миров, чтобы новый режим был похож на веб.
