# MPI C++ Cheatsheet

Личная шпаргалка по MPI на C++: краткая теория, рабочие примеры,
подводные камни. 

## Быстрый старт

    cmake -S . -B build
    cmake --build build -j
    mpirun -np 4 ./build/bin/hello

## Документация

- [00 — Установка и окружение](docs/00-setup.md)
- [01 — Hello world](docs/01-hello-world.md)
- [02 — Point-to-point](docs/02-point-to-point.md)
- [03 — Коллективные операции](docs/03-collective.md)
- [04 — Неблокирующие операции](docs/04-nonblocking.md)
- [05 — Persistent-запросы](docs/05-persistent.md)
- [06 — Топологии](docs/06-topologies.md)
- [07 — Коммуникаторы и группы](docs/07-communicators.md)
- [08 — Подводные камни](docs/08-pitfalls.md)
- [09 — Метод прогонки (метод Яненко)](docs/09-tridiag.md)

## Примеры

- [`common/`](examples/common/) — общий код (`MpiEnvironment`, парсер, `block_for`)
- [`01_hello`](examples/01_hello/README.md) — минимальная MPI-программа
- [`02_matvec`](examples/02_matvec/README.md) — умножение матрицы на вектор:
  - `matvec_send` — на `MPI_Send`/`MPI_Recv`
  - `matvec` — на `MPI_Bcast`/`MPI_Scatterv`/`MPI_Gatherv`
- [`03_ring`](examples/03_ring/README.md) — кольцевой сдвиг на `MPI_Isend`/`MPI_Irecv`
- [`04_persistent`](examples/04_persistent/README.md) — кольцевой сдвиг на `Send_init`/`Startall`
- [`05_topo`](examples/05_topo/README.md) — декартова топология (`Cart_create`/`Cart_shift`)
- [`06_split`](examples/06_split/README.md) — подкоммуникаторы (`Comm_split`)
- [`07_tridiag`](examples/07_tridiag/README.md) — параллельная прогонка (метод Яненко)

## Сборка

- CMake ≥ 3.16
- Компилятор с поддержкой C++17
- MPI (OpenMPI или MPICH), `find_package(MPI)` должен находить `MPI::MPI_CXX`