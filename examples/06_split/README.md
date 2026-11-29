# 06_split

Разбиение `MPI_COMM_WORLD` на две группы по чётности ранга через
`MPI_Comm_split`. В чётной группе — `Allreduce` с суммой, в нечётной —
с максимумом. Проверяет, что коллективные операции в подкоммуникаторе
не затрагивают чужую группу.

## Сборка и запуск

Из корня репозитория:

    cmake -S . -B build
    cmake --build build -j
    mpirun -np 4 ./build/bin/split --verify

`--verify` проверяет результат `Allreduce` в каждой группе.

Без `--verify` печатает `world_rank`, `color`, `sub_rank`/`sub_size`, `result`.

## Ожидаемый вывод с `--verify`

    OK (split into 2 groups, even: sum, odd: max)

## Что демонстрирует

- `MPI_Comm_split` — разбиение по `color`, порядок по `key`.
- `MPI_Comm_rank`/`MPI_Comm_size` в подкоммуникаторе.
- `MPI_Allreduce` внутри подкоммуникатора — изоляция от чужой группы.
- `MPI_Comm_free` — освобождение подкоммуникатора.

## Замечания

- `sub_rank` внутри группы — это позиция по `key`, а не `world_rank`.
- `color = MPI_UNDEFINED` даёт `MPI_COMM_NULL`; вызывать `Comm_rank` на нём нельзя.
- `MPI_Comm_free(&sub)` обязателен: подкоммуникатор — ресурс.
- При нечётном `size` группы разного размера — это нормально, `Allreduce`
  в каждой независим.

## См. также

- [`docs/07-communicators.md`](../../docs/07-communicators.md) — теория коммуникаторов и групп