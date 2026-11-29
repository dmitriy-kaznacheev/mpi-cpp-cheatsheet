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

    // Подбираем 2D-сетку: dims[0] * dims[1] == size
    int dims[2] = {0, 0};
    MPI_Dims_create(size, 2, dims);

    // Периодичность: по первому измерению — тор, по второму — нет
    int periods[2] = {1, 0};
    int reorder = 1;

    MPI_Comm cart;
    MPI_Cart_create(MPI_COMM_WORLD, 2, dims, periods, reorder, &cart);

    // Ранг в cart может отличаться от rank в MPI_COMM_WORLD из-за reorder
    int cart_rank = 0;
    MPI_Comm_rank(cart, &cart_rank);

    int coords[2];
    MPI_Cart_coords(cart, cart_rank, 2, coords);

    // Соседи по первому измерению (периодическому)
    int src0, dst0;
    MPI_Cart_shift(cart, 0, 1, &src0, &dst0);

    // Соседи по второму измерению (непериодическому)
    int src1, dst1;
    MPI_Cart_shift(cart, 1, 1, &src1, &dst1);

    if (!verify) {
      std::cout << "world_rank=" << rank << " cart_rank=" << cart_rank
                << " coords=(" << coords[0] << "," << coords[1] << ")"
                << " dim0: src=" << src0 << " dst=" << dst0
                << " dim1: src=" << src1 << " dst=" << dst1 << "\n";
    } else {
      // Проверка: сдвиг по периодической размерности 0.
      // Каждый отправляет свой cart_rank соседу dst0 и принимает от src0.
      int send_val = cart_rank;
      int recv_val = -1;

      MPI_Sendrecv(&send_val, 1, MPI_INT, dst0, 0, &recv_val, 1, MPI_INT, src0,
                   0, cart, MPI_STATUS_IGNORE);

      // Ожидаемое: сосед слева по измерению 0.
      // Координата x уменьшается на 1 с заворотом.
      int expected_coords[2] = {(coords[0] - 1 + dims[0]) % dims[0], coords[1]};
      int expected_rank = -1;
      MPI_Cart_rank(cart, expected_coords, &expected_rank);

      if (recv_val != expected_rank) {
        std::cerr << "cart_rank " << cart_rank << ": expected " << expected_rank
                  << ", got " << recv_val << "\n";
        return EXIT_FAILURE;
      }

      // Собираем статус со всех, чтобы напечатать OK только если все прошли
      int local_ok = 1;
      int global_ok = 0;
      MPI_Allreduce(&local_ok, &global_ok, 1, MPI_INT, MPI_MIN, cart);

      if (global_ok && cart_rank == 0) {
        std::cout << "OK (topology shift, dims=" << dims[0] << "x" << dims[1]
                  << ", periodic dim0)\n";
      }
    }

    MPI_Comm_free(&cart);
  } catch (const std::exception &e) {
    std::cerr << "Fatal: " << e.what() << "\n";
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}