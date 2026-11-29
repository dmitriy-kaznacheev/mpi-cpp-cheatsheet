#include "common.hpp"

using namespace mpi_cheatsheet;

int main(int argc, char **argv) {
  try {
    MpiEnvironment mpi_env{argc, argv};

    int rank = 0, size = 0;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    auto args = par_parse_args(argc, argv, rank);
    if (!args) {
      return EXIT_FAILURE;
    }

    bool verify = args->verify;

    // Цвет: 0 для чётных, 1 для нечётных. key = rank для стабильного порядка.
    int color = rank % 2;
    int key = rank;

    MPI_Comm sub;
    MPI_Comm_split(MPI_COMM_WORLD, color, key, &sub);

    int sub_rank = 0, sub_size = 0;
    MPI_Comm_rank(sub, &sub_rank);
    MPI_Comm_size(sub, &sub_size);

    // В чётной группе — сумма, в нечётной — максимум.
    int local_val = sub_rank; // 0, 1, 2, ... внутри группы
    int result = -1;
    if (color == 0) {
      MPI_Allreduce(&local_val, &result, 1, MPI_INT, MPI_SUM, sub);
    } else {
      MPI_Allreduce(&local_val, &result, 1, MPI_INT, MPI_MAX, sub);
    }

    if (!verify) {
      std::cout << "world_rank=" << rank << " color=" << color
                << " sub_rank=" << sub_rank << "/" << sub_size
                << " result=" << result << "\n";
    } else {
      // Ожидаемое значение внутри группы
      int expected = -1;
      if (color == 0) {
        expected = (sub_size - 1) * sub_size / 2; // сумма 0..sub_size-1
      } else {
        expected = sub_size - 1; // максимум 0..sub_size-1
      }

      int local_ok = (result == expected) ? 1 : 0;

      // Согласуем статус по всему MPI_COMM_WORLD, чтобы печатать OK
      // только если все процессы прошли проверку.
      int global_ok = 0;
      MPI_Allreduce(&local_ok, &global_ok, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);

      if (!local_ok) {
        std::cerr << "world_rank " << rank << ": expected " << expected
                  << ", got " << result << "\n";
      }
      if (global_ok && rank == 0) {
        std::cout << "OK (split into 2 groups, " << "even: sum, odd: max)\n";
      }

      if (!global_ok) {
        MPI_Comm_free(&sub);
        return EXIT_FAILURE;
      }
    }

    MPI_Comm_free(&sub);
  } catch (const std::exception &e) {
    std::cerr << "Fatal: " << e.what() << "\n";
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}