#include "common.hpp"
#include <cmath>
#include <iostream>
#include <mpi.h>
#include <vector>

using namespace mpi_cheatsheet;

// Последовательная прогонка — эталон для проверки.
void thomas_serial(int N, const std::vector<double> &a,
                   const std::vector<double> &b, const std::vector<double> &c,
                   const std::vector<double> &d, std::vector<double> &x) {
  std::vector<double> alpha(N), beta(N);
  alpha[0] = c[0] / b[0];
  beta[0] = d[0] / b[0];
  for (int i = 1; i < N; ++i) {
    double denom = b[i] - a[i] * alpha[i - 1];
    alpha[i] = c[i] / denom;
    beta[i] = (d[i] - a[i] * beta[i - 1]) / denom;
  }
  x[N - 1] = beta[N - 1];
  for (int i = N - 2; i >= 0; --i) {
    x[i] = beta[i] - alpha[i] * x[i + 1];
  }
}

// Решает a[i]x[i-1] + b[i]x[i] + c[i]x[i+1] = rhs[i] на [l, r]
// с x[l] = left_bc, x[r] = right_bc.
// Прямой ход: i < n - 1 (правая граница фиксирована).
void thomas_block(int l, int r, const std::vector<double> &a,
                  const std::vector<double> &b, const std::vector<double> &c,
                  const std::vector<double> &rhs, std::vector<double> &x,
                  double left_bc, double right_bc) {
  int n = r - l + 1;
  std::vector<double> alpha(n), beta(n);

  alpha[0] = 0.0;
  beta[0] = left_bc;
  for (int i = 1; i < n - 1; ++i) {
    int gi = l + i;
    double denom = b[gi] - a[gi] * alpha[i - 1];
    alpha[i] = c[gi] / denom;
    beta[i] = (rhs[gi] - a[gi] * beta[i - 1]) / denom;
  }

  x[r] = right_bc;
  for (int i = n - 2; i >= 0; --i) {
    int gi = l + i;
    x[gi] = beta[i] - alpha[i] * x[gi + 1];
  }
}

// Метод Яненко: предрешения u, v, w -> малая система для Z -> восстановление.
void thomas_parallel(int N, int rank, int size, const std::vector<double> &a,
                     const std::vector<double> &b, const std::vector<double> &c,
                     const std::vector<double> &d, std::vector<double> &x) {
  int step = (N - 1) / size;
  int l = rank * step;
  int r = (rank + 1) * step;

  std::vector<double> zeros(N, 0.0);
  std::vector<double> u(N, 0.0), v(N, 0.0), w(N, 0.0);

  // 1. Три локальные прогонки на отрезке [l, r]
  // u — частное решение неоднородной системы (rhs=d, BC=0,0)
  // v — однородное с левой BC (rhs=0, BC=1,0)
  // w — однородное с правой BC (rhs=0, BC=0,1)
  thomas_block(l, r, a, b, c, d, u, 0.0, 0.0);
  thomas_block(l, r, a, b, c, zeros, v, 1.0, 0.0);
  thomas_block(l, r, a, b, c, zeros, w, 0.0, 1.0);

  // 2. Локальные вклады в уравнения для стыков Z[rank] и Z[rank + 1].
  // [0] диагональ Z[rank] (узел l), [1] наддиагональ Z[rank+1],
  // [2] правая часть (узел l),
  // [3] поддиагональ Z[rank] (узел r), [4] диагональ Z[rank+1],
  // [5] правая часть (узел r).
  double local_coeffs[6] = {0.0};

  // Уравнение узла l: x[l] = Z[rank], x[l+1] = u[l+1] + Z[rank]*v[l+1] +
  // Z[rank+1]*w[l+1]
  local_coeffs[0] = c[l] * v[l + 1];
  local_coeffs[1] = c[l] * w[l + 1];
  local_coeffs[2] = -c[l] * u[l + 1];
  if (rank == 0) {
    local_coeffs[0] += b[0];
    local_coeffs[2] += d[0];
  }

  // Уравнение узла r: x[r-1] = u[r-1] + Z[rank]*v[r-1] + Z[rank+1]*w[r-1], x[r]
  // = Z[rank+1]
  local_coeffs[3] = a[r] * v[r - 1];
  local_coeffs[4] = a[r] * w[r - 1] + b[r];
  local_coeffs[5] = d[r] - a[r] * u[r - 1];

  // 3. Собираем вклады на процессе 0 и решаем систему размера (size + 1)
  std::vector<double> all_coeffs;
  if (rank == 0) {
    all_coeffs.resize(6 * size);
  }
  MPI_Gather(local_coeffs, 6, MPI_DOUBLE, all_coeffs.data(), 6, MPI_DOUBLE, 0,
             MPI_COMM_WORLD);

  std::vector<double> Z(size + 1, 0.0);
  if (rank == 0) {
    int M = size + 1;
    std::vector<double> za(M, 0.0), zb(M, 0.0), zc(M, 0.0), zd(M, 0.0);

    for (int p = 0; p < size; ++p) {
      // Уравнение для стыка p (вклад от узла l процесса p)
      zb[p] += all_coeffs[6 * p + 0];
      zc[p] += all_coeffs[6 * p + 1];
      zd[p] += all_coeffs[6 * p + 2];

      // Уравнение для стыка p + 1 (вклад от узла r процесса p)
      za[p + 1] += all_coeffs[6 * p + 3];
      zb[p + 1] += all_coeffs[6 * p + 4];
      zd[p + 1] += all_coeffs[6 * p + 5];
    }

    thomas_serial(M, za, zb, zc, zd, Z);
  }

  // 4. Рассылаем стыковые значения Z всем процессам
  MPI_Bcast(Z.data(), size + 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);

  // 5. Восстанавливаем локальную часть решения и собираем полный вектор x
  std::vector<double> x_local(step);
  for (int i = 0; i < step; ++i) {
    int gi = l + i;
    x_local[i] = u[gi] + Z[rank] * v[gi] + Z[rank + 1] * w[gi];
  }

  MPI_Allgather(x_local.data(), step, MPI_DOUBLE, x.data(), step, MPI_DOUBLE,
                MPI_COMM_WORLD);
  x[N - 1] = Z[size];
}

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

    int N = args->count;
    bool verify = args->verify;

    if ((N - 1) % size != 0 || (N - 1) / size < 2) {
      if (rank == 0) {
        std::cerr << "Некорректный размер: N-1 должно делиться на size и быть "
                     ">= 2*size\n";
      }
      return EXIT_FAILURE;
    }

    std::vector<double> a(N, -1.0), b(N, 4.0), c(N, -1.0), d(N, 1.0);
    a[0] = 0.0;
    c[N - 1] = 0.0;

    std::vector<double> x_par(N, 0.0);
    thomas_parallel(N, rank, size, a, b, c, d, x_par);

    if (verify && rank == 0) {
      std::vector<double> x_seq(N, 0.0);
      thomas_serial(N, a, b, c, d, x_seq);

      double max_err = 0.0;
      for (int i = 0; i < N; ++i) {
        max_err = std::max(max_err, std::abs(x_par[i] - x_seq[i]));
      }
      if (max_err < 1e-10) {
        std::cout << "OK (max diff = " << max_err << ")\n";
      } else {
        std::cout << "FAIL (max diff = " << max_err << ")\n";
        return EXIT_FAILURE;
      }
    } else if (!verify) {
      if (rank == 0) {
        for (int i = 0; i < N; ++i) {
          std::cout << "x[" << i << "] = " << x_par[i] << "\n";
        }
      }
    }
  } catch (const std::exception &e) {
    std::cerr << "Fatal: " << e.what() << "\n";
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}