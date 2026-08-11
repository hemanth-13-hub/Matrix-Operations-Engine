#ifndef MATRIX_HPP
#define MATRIX_HPP

#include <vector>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <random>
#include <stdexcept>
#include <string>
#include <algorithm>

class Matrix {
private:
    size_t rows;
    size_t cols;
    std::vector<std::vector<double>> data;

    static constexpr double EPSILON = 1e-12;

public:
    // ==========================================
    // Constructors & Destructor
    // ==========================================
    
    Matrix() : rows(0), cols(0) {}

    Matrix(size_t r, size_t c, double initialVal = 0.0)
        : rows(r), cols(c), data(r, std::vector<double>(c, initialVal)) {}

    Matrix(const std::vector<std::vector<double>>& grid) {
        rows = grid.size();
        cols = rows > 0 ? grid[0].size() : 0;
        for (size_t i = 0; i < rows; ++i) {
            if (grid[i].size() != cols) {
                throw std::invalid_argument("All rows must have the same number of columns.");
            }
        }
        data = grid;
    }

    Matrix(std::initializer_list<std::initializer_list<double>> list) {
        rows = list.size();
        cols = rows > 0 ? list.begin()->size() : 0;
        data.reserve(rows);
        for (const auto& row : list) {
            if (row.size() != cols) {
                throw std::invalid_argument("All rows must have the same number of columns.");
            }
            data.emplace_back(row);
        }
    }

    ~Matrix() = default;

    // ==========================================
    // Getters & Accessors
    // ==========================================

    size_t getRows() const { return rows; }
    size_t getCols() const { return cols; }
    const std::vector<std::vector<double>>& getData() const { return data; }

    double& operator()(size_t r, size_t c) {
        if (r >= rows || c >= cols) {
            throw std::out_of_range("Matrix index out of bounds.");
        }
        return data[r][c];
    }

    const double& operator()(size_t r, size_t c) const {
        if (r >= rows || c >= cols) {
            throw std::out_of_range("Matrix index out of bounds.");
        }
        return data[r][c];
    }

    double& at(size_t r, size_t c) {
        return (*this)(r, c);
    }

    const double& at(size_t r, size_t c) const {
        return (*this)(r, c);
    }

    // ==========================================
    // Factory Functions
    // ==========================================

    static Matrix identity(size_t n) {
        Matrix result(n, n, 0.0);
        for (size_t i = 0; i < n; ++i) {
            result.data[i][i] = 1.0;
        }
        return result;
    }

    static Matrix zero(size_t r, size_t c) {
        return Matrix(r, c, 0.0);
    }

    static Matrix random(size_t r, size_t c, double minVal = 0.0, double maxVal = 1.0) {
        Matrix result(r, c);
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<double> dis(minVal, maxVal);

        for (size_t i = 0; i < r; ++i) {
            for (size_t j = 0; j < c; ++j) {
                result.data[i][j] = dis(gen);
            }
        }
        return result;
    }

    // ==========================================
    // 1. Arithmetic Operations
    // ==========================================

    // Matrix Addition (A + B)
    Matrix operator+(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for addition.");
        }
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                result.data[i][j] = data[i][j] + other.data[i][j];
            }
        }
        return result;
    }

    // Matrix Subtraction (A - B)
    Matrix operator-(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for subtraction.");
        }
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                result.data[i][j] = data[i][j] - other.data[i][j];
            }
        }
        return result;
    }

    // Matrix Multiplication (A * B)
    Matrix operator*(const Matrix& other) const {
        if (cols != other.rows) {
            throw std::invalid_argument("Matrix inner dimensions must agree for multiplication.");
        }
        Matrix result(rows, other.cols, 0.0);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t k = 0; k < cols; ++k) {
                for (size_t j = 0; j < other.cols; ++j) {
                    result.data[i][j] += data[i][k] * other.data[k][j];
                }
            }
        }
        return result;
    }

    // Scalar Multiplication (A * k)
    Matrix operator*(double scalar) const {
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                result.data[i][j] = data[i][j] * scalar;
            }
        }
        return result;
    }

    // Friend Scalar Multiplication (k * A)
    friend Matrix operator*(double scalar, const Matrix& mat) {
        return mat * scalar;
    }

    // Hadamard Product (Element-wise multiplication)
    Matrix hadamard(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for Hadamard product.");
        }
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                result.data[i][j] = data[i][j] * other.data[i][j];
            }
        }
        return result;
    }

    // Kronecker Tensor Product (A ⊗ B)
    Matrix kronecker(const Matrix& other) const {
        size_t r1 = rows, c1 = cols;
        size_t r2 = other.rows, c2 = other.cols;
        Matrix result(r1 * r2, c1 * c2);
        for (size_t i = 0; i < r1; ++i) {
            for (size_t j = 0; j < c1; ++j) {
                double a = data[i][j];
                for (size_t k = 0; k < r2; ++k) {
                    for (size_t l = 0; l < c2; ++l) {
                        result.data[i * r2 + k][j * c2 + l] = a * other.data[k][l];
                    }
                }
            }
        }
        return result;
    }

    // Matrix Power (M^p for integer p >= 0)
    Matrix power(int p) const {
        if (rows != cols) {
            throw std::invalid_argument("Matrix power is only defined for square matrices.");
        }
        if (p < 0) {
            throw std::invalid_argument("Matrix power exponent must be non-negative (p >= 0).");
        }
        if (p == 0) {
            return Matrix::identity(rows);
        }
        Matrix result = Matrix::identity(rows);
        Matrix base = *this;
        int exp = p;
        while (exp > 0) {
            if (exp % 2 == 1) {
                result = result * base;
            }
            if (exp > 1) {
                base = base * base;
            }
            exp /= 2;
        }
        return result;
    }

    // ==========================================
    // 2. Binary / Boolean Operations
    // ==========================================

    // Binarize elements based on a threshold
    Matrix binarize(double threshold = 0.0) const {
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                result.data[i][j] = (data[i][j] > threshold) ? 1.0 : 0.0;
            }
        }
        return result;
    }

    // Logical OR (|)
    Matrix operator|(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for Logical OR.");
        }
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                bool a = std::abs(data[i][j]) > EPSILON;
                bool b = std::abs(other.data[i][j]) > EPSILON;
                result.data[i][j] = (a || b) ? 1.0 : 0.0;
            }
        }
        return result;
    }

    // Logical AND (&)
    Matrix operator&(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for Logical AND.");
        }
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                bool a = std::abs(data[i][j]) > EPSILON;
                bool b = std::abs(other.data[i][j]) > EPSILON;
                result.data[i][j] = (a && b) ? 1.0 : 0.0;
            }
        }
        return result;
    }

    // Logical XOR (^)
    Matrix operator^(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for Logical XOR.");
        }
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                bool a = std::abs(data[i][j]) > EPSILON;
                bool b = std::abs(other.data[i][j]) > EPSILON;
                result.data[i][j] = (a != b) ? 1.0 : 0.0;
            }
        }
        return result;
    }

    // Bitwise NOT (~)
    Matrix operator~() const {
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                bool a = std::abs(data[i][j]) > EPSILON;
                result.data[i][j] = (!a) ? 1.0 : 0.0;
            }
        }
        return result;
    }

    // Boolean product (A ⊙ B)
    Matrix booleanProduct(const Matrix& other) const {
        if (cols != other.rows) {
            throw std::invalid_argument("Matrix inner dimensions must agree for Boolean product.");
        }
        Matrix result(rows, other.cols, 0.0);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < other.cols; ++j) {
                bool val = false;
                for (size_t k = 0; k < cols; ++k) {
                    bool a = std::abs(data[i][k]) > EPSILON;
                    bool b = std::abs(other.data[k][j]) > EPSILON;
                    if (a && b) {
                        val = true;
                        break;
                    }
                }
                result.data[i][j] = val ? 1.0 : 0.0;
            }
        }
        return result;
    }

    // ==========================================
    // 3. Solvers & Transformations
    // ==========================================

    // Transpose
    Matrix transpose() const {
        Matrix result(cols, rows);
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                result.data[j][i] = data[i][j];
            }
        }
        return result;
    }

    // Determinant using Gaussian elimination with partial pivoting (O(n^3))
    double determinant() const {
        if (rows != cols) {
            throw std::invalid_argument("Determinant is only defined for square matrices.");
        }
        size_t n = rows;
        Matrix temp(*this);
        double det = 1.0;

        for (size_t i = 0; i < n; ++i) {
            // Partial pivoting: find max pivot in column i
            size_t maxRow = i;
            for (size_t k = i + 1; k < n; ++k) {
                if (std::abs(temp.data[k][i]) > std::abs(temp.data[maxRow][i])) {
                    maxRow = k;
                }
            }

            if (std::abs(temp.data[maxRow][i]) < EPSILON) {
                return 0.0; // Singular matrix
            }

            if (maxRow != i) {
                std::swap(temp.data[i], temp.data[maxRow]);
                det = -det; // Row swap flips sign of determinant
            }

            det *= temp.data[i][i];

            for (size_t k = i + 1; k < n; ++k) {
                double factor = temp.data[k][i] / temp.data[i][i];
                for (size_t j = i + 1; j < n; ++j) {
                    temp.data[k][j] -= factor * temp.data[i][j];
                }
            }
        }

        return det;
    }

    // Inverse using Gauss-Jordan elimination with partial pivoting
    Matrix inverse() const {
        if (rows != cols) {
            throw std::invalid_argument("Inverse is only defined for square matrices.");
        }
        size_t n = rows;
        
        // Create augmented matrix [A | I]
        std::vector<std::vector<double>> aug(n, std::vector<double>(2 * n, 0.0));
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                aug[i][j] = data[i][j];
            }
            aug[i][n + i] = 1.0;
        }

        // Gauss-Jordan elimination
        for (size_t i = 0; i < n; ++i) {
            // Find pivot
            size_t maxRow = i;
            for (size_t k = i + 1; k < n; ++k) {
                if (std::abs(aug[k][i]) > std::abs(aug[maxRow][i])) {
                    maxRow = k;
                }
            }

            if (std::abs(aug[maxRow][i]) < EPSILON) {
                throw std::invalid_argument("Matrix is singular and cannot be inverted.");
            }

            if (maxRow != i) {
                std::swap(aug[i], aug[maxRow]);
            }

            double pivot = aug[i][i];
            for (size_t j = 0; j < 2 * n; ++j) {
                aug[i][j] /= pivot;
            }

            for (size_t k = 0; k < n; ++k) {
                if (k != i) {
                    double factor = aug[k][i];
                    for (size_t j = 0; j < 2 * n; ++j) {
                        aug[k][j] -= factor * aug[i][j];
                    }
                }
            }
        }

        // Extract inverse
        Matrix result(n, n);
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                result.data[i][j] = aug[i][n + j];
            }
        }
        return result;
    }

    // Solve system Ax = b for x using Gauss-Jordan elimination
    Matrix solve(const Matrix& b) const {
        if (rows != cols) {
            throw std::invalid_argument("Coefficient matrix A must be square.");
        }
        if (b.rows != rows) {
            throw std::invalid_argument("Right-hand side vector/matrix b must match row dimension of A.");
        }

        size_t n = rows;
        size_t bCols = b.cols;

        // Create augmented matrix [A | b]
        std::vector<std::vector<double>> aug(n, std::vector<double>(n + bCols, 0.0));
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                aug[i][j] = data[i][j];
            }
            for (size_t j = 0; j < bCols; ++j) {
                aug[i][n + j] = b.data[i][j];
            }
        }

        // Gauss-Jordan elimination
        for (size_t i = 0; i < n; ++i) {
            size_t maxRow = i;
            for (size_t k = i + 1; k < n; ++k) {
                if (std::abs(aug[k][i]) > std::abs(aug[maxRow][i])) {
                    maxRow = k;
                }
            }

            if (std::abs(aug[maxRow][i]) < EPSILON) {
                throw std::invalid_argument("Matrix A is singular; linear system has no unique solution.");
            }

            if (maxRow != i) {
                std::swap(aug[i], aug[maxRow]);
            }

            double pivot = aug[i][i];
            for (size_t j = 0; j < n + bCols; ++j) {
                aug[i][j] /= pivot;
            }

            for (size_t k = 0; k < n; ++k) {
                if (k != i) {
                    double factor = aug[k][i];
                    for (size_t j = 0; j < n + bCols; ++j) {
                        aug[k][j] -= factor * aug[i][j];
                    }
                }
            }
        }

        Matrix x(n, bCols);
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < bCols; ++j) {
                x.data[i][j] = aug[i][n + j];
            }
        }
        return x;
    }

    // ==========================================
    // 4. Properties
    // ==========================================

    // Matrix Trace
    double trace() const {
        if (rows != cols) {
            throw std::invalid_argument("Trace is only defined for square matrices.");
        }
        double tr = 0.0;
        for (size_t i = 0; i < rows; ++i) {
            tr += data[i][i];
        }
        return tr;
    }

    // Frobenius Norm
    double norm() const {
        double sum = 0.0;
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                sum += data[i][j] * data[i][j];
            }
        }
        return std::sqrt(sum);
    }

    // Check if matrix is symmetric
    bool isSymmetric(double eps = 1e-9) const {
        if (rows != cols) return false;
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = i + 1; j < cols; ++j) {
                if (std::abs(data[i][j] - data[j][i]) > eps) {
                    return false;
                }
            }
        }
        return true;
    }

    // ==========================================
    // Comparison Operators
    // ==========================================

    bool operator==(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) return false;
        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                if (std::abs(data[i][j] - other.data[i][j]) > EPSILON) {
                    return false;
                }
            }
        }
        return true;
    }

    bool operator!=(const Matrix& other) const {
        return !(*this == other);
    }

    // ==========================================
    // Serialization & Formatting
    // ==========================================

    std::string toJson() const {
        std::ostringstream ss;
        ss << "[";
        for (size_t i = 0; i < rows; ++i) {
            ss << "[";
            for (size_t j = 0; j < cols; ++j) {
                ss << data[i][j];
                if (j + 1 < cols) ss << ", ";
            }
            ss << "]";
            if (i + 1 < rows) ss << ", ";
        }
        ss << "]";
        return ss.str();
    }

    static Matrix fromJson(const std::string& jsonStr) {
        // Simple JSON array parser for [[val, ...], [val, ...]]
        std::vector<std::vector<double>> grid;
        std::vector<double> currentRow;
        std::string numBuffer;
        bool insideRow = false;

        for (char ch : jsonStr) {
            if (ch == '[') {
                if (!insideRow && !grid.empty()) {
                    // Start of a inner row
                    insideRow = true;
                } else if (insideRow) {
                    // Nested bracket inside row? Ignored.
                } else {
                    insideRow = true;
                }
            } else if (ch == ']') {
                if (!numBuffer.empty()) {
                    currentRow.push_back(std::stod(numBuffer));
                    numBuffer.clear();
                }
                if (!currentRow.empty()) {
                    grid.push_back(currentRow);
                    currentRow.clear();
                }
                insideRow = false;
            } else if (ch == ',' || ch == ' ') {
                if (!numBuffer.empty()) {
                    currentRow.push_back(std::stod(numBuffer));
                    numBuffer.clear();
                }
            } else if ((ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '+' || ch == 'e' || ch == 'E') {
                numBuffer += ch;
            }
        }
        return Matrix(grid);
    }

    friend std::ostream& operator<<(std::ostream& os, const Matrix& mat) {
        for (size_t i = 0; i < mat.rows; ++i) {
            os << "[ ";
            for (size_t j = 0; j < mat.cols; ++j) {
                os << std::setw(8) << std::setprecision(4) << mat.data[i][j] << " ";
            }
            os << "]\n";
        }
        return os;
    }
};

#endif // MATRIX_HPP
