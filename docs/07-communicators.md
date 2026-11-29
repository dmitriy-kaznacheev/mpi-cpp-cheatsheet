# 07 — Коммуникаторы и группы

Коммуникатор — это множество процессов, внутри которого возможны обмены.
`MPI_COMM_WORLD` включает всех; подкоммуникаторы позволяют изолировать
группы: обмен «внутри группы» не виден снаружи, коллективные операции
не затрагивают чужие процессы.

## Зачем

1. **Изоляция.** Разные группы решают разные задачи; `Bcast` внутри
   группы не блокирует чужие процессы.
2. **Разные роли.** «Клиенты» и «серверы», «чётные» и «нечётные» —
   каждая группа со своей логикой обмена.
3. **Коллективные операции по подмножеству.** `Reduce` только по группе,
   а не по всему `MPI_COMM_WORLD`.

## `MPI_Comm_split`

```cpp
int MPI_Comm_split(MPI_Comm comm, int color, int key, MPI_Comm* newcomm);
```

- `color` — «цвет» группы. Процессы с одинаковым `color` попадают в один
  подкоммуникатор. `MPI_UNDEFINED` — процесс не входит ни в один
  (получает `MPI_COMM_NULL`).
- `key` — порядок рангов внутри новой группы. Процессы сортируются по
  `key`, и `rank` в `newcomm` — это позиция в отсортированном порядке.
  Если `key` у всех одинаковый — порядок может быть любым
  (обычно совпадает с исходным, но не гарантируется).
- `newcomm` — результат. Для процессов с `color = MPI_UNDEFINED` —
  `MPI_COMM_NULL`.

Пример: разбить `MPI_COMM_WORLD` на чётные и нечётные.

```cpp
int color = rank % 2;
int key = rank;
MPI_Comm sub;
MPI_Comm_split(MPI_COMM_WORLD, color, key, &sub);

int sub_rank, sub_size;
MPI_Comm_rank(sub, &sub_rank);
MPI_Comm_size(sub, &sub_size);
// для чётных: sub_rank = 0, 1, 2, ... (в порядке возрастания rank)
```

## `MPI_Comm_dup`

```cpp
int MPI_Comm_dup(MPI_Comm comm, MPI_Comm* newcomm);
```

Копия коммуникатора с тем же составом, но **отдельным контекстом**.
Нужна, когда две библиотеки используют `MPI_COMM_WORLD` и могут
«пересечься» тегами: у каждой свой `dup`, и обмены не смешиваются.

## Группы

Коммуникатор — это (группа процессов + контекст). Группу можно достать:

```cpp
MPI_Group group;
MPI_Comm_group(comm, &group);

int size;
MPI_Group_size(group, &size);

// пересечение, объединение, разность
MPI_Group group2, result;
MPI_Group_intersection(group, group2, &result);
MPI_Group_union(group, group2, &result);
MPI_Group_difference(group, group2, &result);

MPI_Group_free(&group);
```

Группы полезны для «кто с кем»: например, выделить подмножество
процессов для `Reduce`, не создавая новый коммуникатор. Но чаще
проще `Comm_split`.

## `MPI_Comm_free`

```cpp
MPI_Comm_free(&comm);
```

Освобождает коммуникатор. **Обязательно** для всех, кроме
`MPI_COMM_WORLD` и `MPI_COMM_SELF` (их освобождать нельзя).

## Пример: две группы с разной логикой

```cpp
// первая половина процессов — «группа A», вторая — «группа B»
int color = (rank < size / 2) ? 0 : 1;
MPI_Comm sub;
MPI_Comm_split(MPI_COMM_WORLD, color, rank, &sub);

int sub_rank, sub_size;
MPI_Comm_rank(sub, &sub_rank);
MPI_Comm_size(sub, &sub_size);

if (color == 0) {
  // группа A: сумма по группе
  int val = sub_rank;
  int sum = 0;
  MPI_Allreduce(&val, &sum, 1, MPI_INT, MPI_SUM, sub);
  // sum — сумма только по группе A
} else {
  // группа B: максимум по группе
  int val = sub_rank;
  int mx = 0;
  MPI_Allreduce(&val, &mx, 1, MPI_INT, MPI_MAX, sub);
  // mx — максимум только по группе B
}

MPI_Comm_free(&sub);
```

Обратите внимание: `MPI_Allreduce` в `sub` **не** затрагивает процессы
другой группы — они в другом коммуникаторе.

## Типичные ошибки

| Ошибка | Последствие |
|---|---|
| Обмен в `MPI_COMM_WORLD` вместо `sub` | Процессы другой группы участвуют — дедлок или неверный результат |
| `color = MPI_UNDEFINED`, но потом `Comm_rank(sub)` | `sub = MPI_COMM_NULL`, вызов — ошибка |
| Забыть `MPI_Comm_free` | Утечка коммуникатора |
| `key` у всех одинаковый и ожидание конкретного порядка | Порядок не гарантирован |
| `Comm_split` на `MPI_COMM_NULL` | Ошибка: `MPI_COMM_NULL` нельзя резать |