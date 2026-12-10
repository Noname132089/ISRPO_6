# Наложение водяного знака на BMP

[![Сборка и тесты](https://github.com/Noname132089/ISRPO5/actions/workflows/ci.yml/badge.svg?branch=main&event=push)](https://github.com/Noname132089/ISRPO5/actions/workflows/ci.yml)

Консольная программа на C++17 принимает исходное изображение и водяной знак. Оба файла должны быть несжатыми 24-битными BMP с заголовком `BITMAPINFOHEADER` и одинаковыми размерами. Программа сохраняет результат в отдельный BMP.

## Сборка и запуск

Понадобятся CMake 3.20 или новее, компилятор с поддержкой C++17 и Python 3 для тестов. Для сборки только программы добавьте `-DBUILD_TESTING=OFF` к первой команде.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/watermark examples/original.bmp examples/watermark.bmp result.bmp
```

Аргументы идут в порядке «исходный файл, файл водяного знака, выходной файл». При ошибке программа выводит причину в `stderr` и завершается с ненулевым кодом возврата.

## Как устроено решение

- `src/bmp_image.*` читает и записывает BMP в двоичном режиме. При чтении использует смещение до пикселей из заголовка и пропускает байты выравнивания в конце каждой строки. В памяти нулевая строка всегда верхняя. При записи нижняя строка идёт первой, а строки дополняются до кратности четырём байтам.
- `src/watermark.*` смешивает соответствующие пиксели. Для каждого канала B, G и R вычисляется `(original + watermark) / 2` с целочисленным делением.
- `src/main.cpp` проверяет аргументы, загружает изображения, вызывает наложение и сохраняет результат.

## Примеры и тесты

| Пример | Исходник | Водяной знак | Ожидаемый результат |
| --- | --- | --- | --- |
| Цветные пиксели, 3 × 2 | [original.bmp](examples/original.bmp) | [watermark.bmp](examples/watermark.bmp) | [expected.bmp](examples/expected.bmp) |
| Пейзаж с надписью DEMO, 192 × 112 | [original.bmp](examples/landscape/original.bmp) | [watermark.bmp](examples/landscape/watermark.bmp) | [expected.bmp](examples/landscape/expected.bmp) |

В примере с пейзажем надпись появляется в правом нижнем углу. Вне надписи и её подложки пиксели совпадают с исходником, потому что в обоих входных файлах там одинаковые цвета.

```bash
python3 examples/make_landscape.py examples/landscape
./build/watermark examples/landscape/original.bmp examples/landscape/watermark.bmp result.bmp
```

```bash
ctest --test-dir build --output-on-failure
```

Тесты сравнивают оба примера с их `expected.bmp` и проверяют повторное чтение результата, обратный порядок строк, смещение пикселей, строки без выравнивания, несовпадающие размеры и ошибки формата или путей. GitHub Actions собирает проект и запускает эти тесты на `ubuntu-latest` и `windows-latest` при `push` в `main` и при pull request в `main`.
