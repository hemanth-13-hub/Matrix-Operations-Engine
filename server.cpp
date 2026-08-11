#include "crow_all.h"
#include "nlohmann/json.hpp"
#include "Matrix.hpp"
#include "Database.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <cstdlib>


using json = nlohmann::json;

// ==========================================
// Global CORS Middleware (applies to every route automatically)
// ==========================================
struct CORSMiddleware {
    struct context {};

    void before_handle(crow::request& req, crow::response& res, context& /*ctx*/) {
        if (req.method == crow::HTTPMethod::Options) {
            res.code = 204;
            res.set_header("Access-Control-Allow-Origin", "*");
            res.set_header("Access-Control-Allow-Methods", "*");
            res.set_header("Access-Control-Allow-Headers", "*");
            res.set_header("Access-Control-Max-Age", "86400");
            res.end();
        }
    }

    void after_handle(crow::request& /*req*/, crow::response& res, context& /*ctx*/) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "*");
        res.set_header("Access-Control-Allow-Headers", "*");
    }
};

// Helper to construct HTTP responses with CORS headers enabled
crow::response makeCorsResponse(const json& bodyJson, int statusCode = 200) {
    crow::response res;
    res.code = statusCode;
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "*");
    res.set_header("Access-Control-Allow-Headers", "*");
    res.set_header("Content-Type", "application/json");
    res.body = bodyJson.dump();
    return res;
}

// Helper to handle OPTIONS preflight requests for CORS
crow::response handleCorsOptions() {
    crow::response res(204);
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "*");
    res.set_header("Access-Control-Allow-Headers", "*");
    return res;
}

// Helper to parse Matrix from nlohmann::json array
Matrix parseMatrixFromJson(const json& j) {
    if (!j.is_array()) {
        throw std::invalid_argument("Matrix JSON must be a 2D array.");
    }
    std::vector<std::vector<double>> grid;
    for (const auto& row : j) {
        if (!row.is_array()) {
            throw std::invalid_argument("Matrix rows must be arrays.");
        }
        std::vector<double> r;
        for (const auto& val : row) {
            if (val.is_number()) {
                r.push_back(val.get<double>());
            } else if (val.is_boolean()) {
                r.push_back(val.get<bool>() ? 1.0 : 0.0);
            } else {
                throw std::invalid_argument("Matrix elements must be numbers or booleans.");
            }
        }
        grid.push_back(r);
    }
    return Matrix(grid);
}

// Helper to parse Matrix from JSON array OR generator specification
Matrix parseMatrixOrGenerator(const json& j) {
    if (j.is_array()) {
        return parseMatrixFromJson(j);
    } else if (j.is_object()) {
        std::string gen = j.value("generator", "random");
        size_t r = j.value("rows", 2);
        size_t c = j.value("cols", 2);
        double minVal = j.value("minVal", 0.0);
        double maxVal = j.value("maxVal", 1.0);
        double val = j.value("val", 1.0);

        if (gen == "identity") {
            size_t n = j.value("n", r);
            return Matrix::identity(n);
        } else if (gen == "constant") {
            return Matrix(r, c, val);
        } else if (gen == "zero") {
            return Matrix::zero(r, c);
        } else {
            return Matrix::random(r, c, minVal, maxVal);
        }
    } else {
        throw std::invalid_argument("Invalid matrix payload format.");
    }
}

// Extract userId from request header, query string, or body
int getUserIdFromRequest(const crow::request& req, const json* body = nullptr) {
    if (body && body->contains("userId") && (*body)["userId"].is_number()) {
        return (*body)["userId"].get<int>();
    }
    std::string headerVal = req.get_header_value("X-User-Id");
    if (!headerVal.empty()) {
        try {
            return std::stoi(headerVal);
        } catch (...) {}
    }
    auto urlParams = crow::query_string(req.url_params);
    if (urlParams.get("userId")) {
        try {
            return std::stoi(urlParams.get("userId"));
        } catch (...) {}
    }
    return 1; // Default guest user ID
}

// ==========================================
// Batch Operation Helpers (N-Matrix Support)
// ==========================================

// batchAdd: element-wise sum of N matrices (ΣMᵢ).
// All matrices must share identical dimensions (r × c).
Matrix batchAdd(const std::vector<Matrix>& matrices) {
    if (matrices.empty()) {
        throw std::invalid_argument("batchAdd requires at least 1 matrix.");
    }
    size_t rows = matrices[0].getRows();
    size_t cols = matrices[0].getCols();
    for (size_t i = 1; i < matrices.size(); ++i) {
        if (matrices[i].getRows() != rows || matrices[i].getCols() != cols) {
            throw std::invalid_argument(
                "Dimension mismatch at matrix " + std::to_string(i + 1) +
                ": expected " + std::to_string(rows) + "x" + std::to_string(cols) +
                " but got " + std::to_string(matrices[i].getRows()) + "x" +
                std::to_string(matrices[i].getCols()) + "."
            );
        }
    }
    Matrix result = matrices[0];
    for (size_t i = 1; i < matrices.size(); ++i) {
        result = result + matrices[i];
    }
    return result;
}

// batchMultiply: sequential chain product M1 x M2 x ... x MN.
// Verifies inner-dimension compatibility: cols_i == rows_{i+1}.
Matrix batchMultiply(const std::vector<Matrix>& matrices) {
    if (matrices.empty()) {
        throw std::invalid_argument("batchMultiply requires at least 1 matrix.");
    }
    Matrix result = matrices[0];
    for (size_t i = 1; i < matrices.size(); ++i) {
        if (result.getCols() != matrices[i].getRows()) {
            throw std::invalid_argument(
                "Inner dimension mismatch between matrix " + std::to_string(i) +
                " (cols=" + std::to_string(result.getCols()) + ") and matrix " +
                std::to_string(i + 1) + " (rows=" + std::to_string(matrices[i].getRows()) + ")."
            );
        }
        result = result * matrices[i];
    }
    return result;
}

int main() {
    crow::App<CORSMiddleware> app;
    Database db("matrix_system.db");

    // ==========================================
    // Root Route: Serve index.html
    // ==========================================
    CROW_ROUTE(app, "/")( []() {
        crow::response res;
        std::ifstream file("index.html");
        if (file.is_open()) {
            std::stringstream buffer;
            buffer << file.rdbuf();
            res.set_header("Content-Type", "text/html");
            res.body = buffer.str();
        } else {
            res.code = 404;
            res.body = "index.html not found";
        }
        return res;
    });

    // ==========================================
    // Preflight OPTIONS routes for CORS
    // ==========================================
    CROW_ROUTE(app, "/api/register").methods("OPTIONS"_method)([](const crow::request&) { return handleCorsOptions(); });
    CROW_ROUTE(app, "/api/login").methods("OPTIONS"_method)([](const crow::request&) { return handleCorsOptions(); });
    CROW_ROUTE(app, "/api/calculate").methods("OPTIONS"_method)([](const crow::request&) { return handleCorsOptions(); });
    CROW_ROUTE(app, "/api/matrices").methods("OPTIONS"_method)([](const crow::request&) { return handleCorsOptions(); });
    CROW_ROUTE(app, "/api/history").methods("OPTIONS"_method)([](const crow::request&) { return handleCorsOptions(); });
    CROW_ROUTE(app, "/api/users/stats").methods("OPTIONS"_method)([](const crow::request&) { return handleCorsOptions(); });

    // ==========================================
    // User Statistics Endpoint
    // ==========================================
    CROW_ROUTE(app, "/api/users/stats").methods("GET"_method)([&db](const crow::request&) {
        try {
            auto [count, users] = db.getRegisteredUserCount();
            json responseBody = {
                {"success", true},
                {"total_users", count},
                {"users", users}
            };
            return makeCorsResponse(responseBody, 200);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", std::string("Server error: ") + e.what()}}, 500);
        }
    });

    // ==========================================
    // Authentication Endpoints
    // ==========================================
    CROW_ROUTE(app, "/api/register").methods("POST"_method)([&db](const crow::request& req) {
        try {
            json body = json::parse(req.body);
            if (!body.contains("username") || !body.contains("password")) {
                return makeCorsResponse({{"success", false}, {"error", "Username and password required."}}, 400);
            }
            std::string username = body["username"].get<std::string>();
            std::string password = body["password"].get<std::string>();

            int userId = db.registerUser(username, password);
            return makeCorsResponse({
                {"success", true},
                {"userId", userId},
                {"username", username},
                {"message", "Registration successful."}
            }, 201);
        } catch (const std::invalid_argument& e) {
            return makeCorsResponse({{"success", false}, {"error", e.what()}}, 400);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", std::string("Server error: ") + e.what()}}, 500);
        }
    });

    CROW_ROUTE(app, "/api/login").methods("POST"_method)([&db](const crow::request& req) {
        try {
            json body = json::parse(req.body);
            if (!body.contains("username") || !body.contains("password")) {
                return makeCorsResponse({{"success", false}, {"error", "Username and password required."}}, 400);
            }
            std::string username = body["username"].get<std::string>();
            std::string password = body["password"].get<std::string>();

            int userId = db.loginUser(username, password);
            if (userId <= 0) {
                return makeCorsResponse({{"success", false}, {"error", "Invalid username or password."}}, 401);
            }
            return makeCorsResponse({
                {"success", true},
                {"userId", userId},
                {"username", username},
                {"message", "Login successful."}
            }, 200);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", std::string("Server error: ") + e.what()}}, 500);
        }
    });

    // ==========================================
    // Endpoint: POST /api/calculate
    // Executes Matrix operations (small or large)
    // ==========================================
    CROW_ROUTE(app, "/api/calculate").methods("POST"_method)([&db](const crow::request& req) {
        try {
            json body = json::parse(req.body);
            if (!body.contains("operation") || !body["operation"].is_string()) {
                return makeCorsResponse({{"success", false}, {"error", "Missing or invalid 'operation' field."}}, 400);
            }

            int userId = getUserIdFromRequest(req, &body);
            std::string op = body["operation"].get<std::string>();
            json responseBody;
            std::vector<std::string> steps;

            if (op == "add" || op == "subtract" || op == "multiply" || op == "hadamard" || 
                op == "or" || op == "and" || op == "xor" || op == "boolean_product") {
                
                if (!body.contains("matrixA") || !body.contains("matrixB")) {
                    return makeCorsResponse({{"success", false}, {"error", "Binary operations require 'matrixA' and 'matrixB'."}}, 400);
                }

                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                Matrix B = parseMatrixOrGenerator(body["matrixB"]);
                Matrix resMat;

                if (op == "add") {
                    steps.push_back("Validated dimensions: Matrix A (" + std::to_string(A.getRows()) + "x" + std::to_string(A.getCols()) + ") and Matrix B (" + std::to_string(B.getRows()) + "x" + std::to_string(B.getCols()) + ").");
                    steps.push_back("Performing element-wise addition: C[i][j] = A[i][j] + B[i][j].");
                    resMat = A + B;
                    steps.push_back("Matrix addition completed successfully.");
                } else if (op == "subtract") {
                    steps.push_back("Validated dimensions: Matrix A (" + std::to_string(A.getRows()) + "x" + std::to_string(A.getCols()) + ") and Matrix B (" + std::to_string(B.getRows()) + "x" + std::to_string(B.getCols()) + ").");
                    steps.push_back("Performing element-wise subtraction: C[i][j] = A[i][j] - B[i][j].");
                    resMat = A - B;
                    steps.push_back("Matrix subtraction completed successfully.");
                } else if (op == "multiply") {
                    steps.push_back("Validated inner dimensions: Matrix A cols (" + std::to_string(A.getCols()) + ") match Matrix B rows (" + std::to_string(B.getRows()) + ").");
                    steps.push_back("Computing dot products for matrix multiplication C = A * B.");
                    resMat = A * B;
                    steps.push_back("Matrix multiplication completed successfully.");
                } else if (op == "hadamard") {
                    steps.push_back("Validated matching dimensions for Hadamard product.");
                    steps.push_back("Computing element-wise product: C[i][j] = A[i][j] * B[i][j].");
                    resMat = A.hadamard(B);
                    steps.push_back("Hadamard product completed successfully.");
                } else if (op == "or") {
                    steps.push_back("Computing element-wise Logical OR (A | B).");
                    resMat = A | B;
                    steps.push_back("Logical OR completed successfully.");
                } else if (op == "and") {
                    steps.push_back("Computing element-wise Logical AND (A & B).");
                    resMat = A & B;
                    steps.push_back("Logical AND completed successfully.");
                } else if (op == "xor") {
                    steps.push_back("Computing element-wise Logical XOR (A ^ B).");
                    resMat = A ^ B;
                    steps.push_back("Logical XOR completed successfully.");
                } else if (op == "boolean_product") {
                    steps.push_back("Computing Boolean Matrix Product C = A ⊙ B using (OR over AND).");
                    resMat = A.booleanProduct(B);
                    steps.push_back("Boolean product completed successfully.");
                }

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "matrix"},
                    {"rows", resMat.getRows()},
                    {"cols", resMat.getCols()},
                    {"result", resMat.getData()},
                    {"steps", steps}
                };

                db.logHistory(op + " Operation", resMat, userId);

            } else if (op == "scalar_multiply") {
                if (!body.contains("matrixA") || !body.contains("scalar")) {
                    return makeCorsResponse({{"success", false}, {"error", "'scalar_multiply' requires 'matrixA' and 'scalar'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                double k = body["scalar"].get<double>();
                steps.push_back("Multiplying each element of Matrix A by scalar k = " + std::to_string(k) + ".");
                Matrix resMat = A * k;
                steps.push_back("Scalar multiplication completed successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "matrix"},
                    {"rows", resMat.getRows()},
                    {"cols", resMat.getCols()},
                    {"result", resMat.getData()},
                    {"steps", steps}
                };
                db.logHistory("Scalar Multiplication", resMat, userId);

            } else if (op == "binarize") {
                if (!body.contains("matrixA")) {
                    return makeCorsResponse({{"success", false}, {"error", "'binarize' requires 'matrixA'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                double threshold = body.value("threshold", 0.0);
                steps.push_back("Binarizing matrix elements with threshold = " + std::to_string(threshold) + ".");
                Matrix resMat = A.binarize(threshold);
                steps.push_back("Binarization completed successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "matrix"},
                    {"rows", resMat.getRows()},
                    {"cols", resMat.getCols()},
                    {"result", resMat.getData()},
                    {"steps", steps}
                };
                db.logHistory("Binarize", resMat, userId);

            } else if (op == "not") {
                if (!body.contains("matrixA")) {
                    return makeCorsResponse({{"success", false}, {"error", "'not' requires 'matrixA'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                steps.push_back("Computing Bitwise NOT (~A) element-wise.");
                Matrix resMat = ~A;
                steps.push_back("Bitwise NOT completed successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "matrix"},
                    {"rows", resMat.getRows()},
                    {"cols", resMat.getCols()},
                    {"result", resMat.getData()},
                    {"steps", steps}
                };
                db.logHistory("Bitwise NOT", resMat, userId);

            } else if (op == "transpose") {
                if (!body.contains("matrixA")) {
                    return makeCorsResponse({{"success", false}, {"error", "'transpose' requires 'matrixA'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                steps.push_back("Swapping rows and columns: C[j][i] = A[i][j].");
                Matrix resMat = A.transpose();
                steps.push_back("Transpose completed successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "matrix"},
                    {"rows", resMat.getRows()},
                    {"cols", resMat.getCols()},
                    {"result", resMat.getData()},
                    {"steps", steps}
                };
                db.logHistory("Transpose", resMat, userId);

            } else if (op == "determinant") {
                if (!body.contains("matrixA")) {
                    return makeCorsResponse({{"success", false}, {"error", "'determinant' requires 'matrixA'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                steps.push_back("Verifying Matrix A is square (" + std::to_string(A.getRows()) + "x" + std::to_string(A.getCols()) + ").");
                steps.push_back("Applying O(n^3) Gaussian Elimination with partial pivoting.");
                double detVal = A.determinant();
                steps.push_back("Determinant calculated successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "scalar"},
                    {"result", detVal},
                    {"steps", steps}
                };
                db.logHistory("Determinant", std::to_string(detVal), userId);

            } else if (op == "inverse") {
                if (!body.contains("matrixA")) {
                    return makeCorsResponse({{"success", false}, {"error", "'inverse' requires 'matrixA'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                steps.push_back("Verifying Matrix A is square (" + std::to_string(A.getRows()) + "x" + std::to_string(A.getCols()) + ").");
                steps.push_back("Constructing augmented matrix [A | I_n].");
                steps.push_back("Performing Gauss-Jordan Elimination with partial pivoting.");
                Matrix resMat = A.inverse();
                steps.push_back("Extracted inverted matrix A^-1 successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "matrix"},
                    {"rows", resMat.getRows()},
                    {"cols", resMat.getCols()},
                    {"result", resMat.getData()},
                    {"steps", steps}
                };
                db.logHistory("Inverse", resMat, userId);

            } else if (op == "solve") {
                if (!body.contains("matrixA") || !body.contains("matrixB")) {
                    return makeCorsResponse({{"success", false}, {"error", "'solve' requires 'matrixA' (system A) and 'matrixB' (vector b)."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                Matrix B = parseMatrixOrGenerator(body["matrixB"]);
                steps.push_back("Solving linear system Ax = b.");
                steps.push_back("Forming augmented system [A | b] and applying Gauss-Jordan Elimination with partial pivoting.");
                Matrix resMat = A.solve(B);
                steps.push_back("Linear system solved successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "matrix"},
                    {"rows", resMat.getRows()},
                    {"cols", resMat.getCols()},
                    {"result", resMat.getData()},
                    {"steps", steps}
                };
                db.logHistory("Solve System Ax=b", resMat, userId);

            } else if (op == "trace") {
                if (!body.contains("matrixA")) {
                    return makeCorsResponse({{"success", false}, {"error", "'trace' requires 'matrixA'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                steps.push_back("Summing diagonal elements A[i][i].");
                double tr = A.trace();
                steps.push_back("Trace calculated successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "scalar"},
                    {"result", tr},
                    {"steps", steps}
                };
                db.logHistory("Trace", std::to_string(tr), userId);

            } else if (op == "norm") {
                if (!body.contains("matrixA")) {
                    return makeCorsResponse({{"success", false}, {"error", "'norm' requires 'matrixA'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                steps.push_back("Computing Frobenius norm: sqrt(sum(A[i][j]^2)).");
                double nm = A.norm();
                steps.push_back("Norm calculated successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "scalar"},
                    {"result", nm},
                    {"steps", steps}
                };
                db.logHistory("Frobenius Norm", std::to_string(nm), userId);

            } else if (op == "is_symmetric") {
                if (!body.contains("matrixA")) {
                    return makeCorsResponse({{"success", false}, {"error", "'is_symmetric' requires 'matrixA'."}}, 400);
                }
                Matrix A = parseMatrixOrGenerator(body["matrixA"]);
                steps.push_back("Checking if Matrix A is square and A[i][j] == A[j][i].");
                bool sym = A.isSymmetric();
                steps.push_back("Symmetry check completed successfully.");

                responseBody = {
                    {"success", true},
                    {"operation", op},
                    {"resultType", "boolean"},
                    {"result", sym},
                    {"steps", steps}
                };
                db.logHistory("Is Symmetric", sym ? "true" : "false", userId);

            } else {
                return makeCorsResponse({{"success", false}, {"error", "Unsupported operation: " + op}}, 400);
            }

            return makeCorsResponse(responseBody, 200);

        } catch (const std::invalid_argument& e) {
            return makeCorsResponse({{"success", false}, {"error", e.what()}}, 400);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", std::string("Server error: ") + e.what()}}, 500);
        }
    });

    // ==========================================
    // Endpoint: GET /api/matrices (User Scoped)
    // ==========================================
    CROW_ROUTE(app, "/api/matrices").methods("GET"_method)([&db](const crow::request& req) {
        try {
            int userId = getUserIdFromRequest(req);
            auto list = db.getSavedMatrices(userId);
            json arr = json::array();
            for (const auto& item : list) {
                json dataArray;
                try {
                    dataArray = json::parse(item.dataJson);
                } catch (...) {
                    dataArray = item.dataJson;
                }
                arr.push_back({
                    {"id", item.id},
                    {"userId", item.userId},
                    {"name", item.name},
                    {"rows", item.rows},
                    {"cols", item.cols},
                    {"data", dataArray},
                    {"createdAt", item.createdAt}
                });
            }
            return makeCorsResponse({{"success", true}, {"matrices", arr}}, 200);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", e.what()}}, 500);
        }
    });

    // ==========================================
    // Endpoint: POST /api/matrices (User Scoped)
    // ==========================================
    CROW_ROUTE(app, "/api/matrices").methods("POST"_method)([&db](const crow::request& req) {
        try {
            json body = json::parse(req.body);
            if (!body.contains("name") || !body["name"].is_string() || !body.contains("data")) {
                return makeCorsResponse({{"success", false}, {"error", "Fields 'name' (string) and 'data' (2D array/generator) are required."}}, 400);
            }
            int userId = getUserIdFromRequest(req, &body);
            std::string name = body["name"].get<std::string>();
            Matrix mat = parseMatrixOrGenerator(body["data"]);

            db.saveMatrix(name, mat, userId);
            return makeCorsResponse({{"success", true}, {"message", "Matrix '" + name + "' saved successfully."}}, 201);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", e.what()}}, 400);
        }
    });

    // ==========================================
    // Endpoint: GET /api/history (User Scoped)
    // ==========================================
    CROW_ROUTE(app, "/api/history").methods("GET"_method)([&db](const crow::request& req) {
        try {
            int userId = getUserIdFromRequest(req);
            auto list = db.getHistory(userId);
            json arr = json::array();
            for (const auto& item : list) {
                json parsedResult;
                try {
                    parsedResult = json::parse(item.resultJson);
                } catch (...) {
                    parsedResult = item.resultJson;
                }
                arr.push_back({
                    {"id", item.id},
                    {"userId", item.userId},
                    {"operation", item.operation},
                    {"result", parsedResult},
                    {"timestamp", item.timestamp}
                });
            }
            return makeCorsResponse({{"success", true}, {"history", arr}}, 200);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", e.what()}}, 500);
        }
    });

    // ==========================================
    // Endpoint: DELETE /api/history (User Scoped)
    // ==========================================
    CROW_ROUTE(app, "/api/history").methods("DELETE"_method)([&db](const crow::request& req) {
        try {
            int userId = getUserIdFromRequest(req);
            json body;
            if (!req.body.empty()) {
                try { body = json::parse(req.body); } catch (...) {}
            }
            if (body.contains("clearAll") && body["clearAll"].get<bool>()) {
                db.clearAllHistory(userId);
                return makeCorsResponse({{"success", true}, {"message", "All history cleared successfully."}}, 200);
            }
            if (body.contains("id") && body["id"].is_number()) {
                int historyId = body["id"].get<int>();
                db.deleteHistoryItem(historyId, userId);
                return makeCorsResponse({{"success", true}, {"message", "History entry deleted."}}, 200);
            }
            return makeCorsResponse({{"success", false}, {"error", "Specify 'id' to delete or 'clearAll': true."}}, 400);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", e.what()}}, 500);
        }
    });

    // ==========================================
    // Endpoint: OPTIONS /api/matrix/batch-op (CORS preflight)
    // ==========================================
    CROW_ROUTE(app, "/api/matrix/batch-op").methods("OPTIONS"_method)([](const crow::request&) { return handleCorsOptions(); });

    // ==========================================
    // Endpoint: POST /api/matrix/batch-op
    // Batch operations across N matrices simultaneously
    // Body: { "operation": "add"|"multiply", "matrices": [ [[...]], [[...]], ... ] }
    // ==========================================
    CROW_ROUTE(app, "/api/matrix/batch-op").methods("POST"_method)([&db](const crow::request& req) {
        try {
            json body = json::parse(req.body);
            if (!body.contains("operation") || !body["operation"].is_string()) {
                return makeCorsResponse({{"success", false}, {"error", "'operation' field (string) is required."}}, 400);
            }
            if (!body.contains("matrices") || !body["matrices"].is_array() || body["matrices"].size() < 2) {
                return makeCorsResponse({{"success", false}, {"error", "'matrices' must be an array of at least 2 matrices."}}, 400);
            }

            int userId = getUserIdFromRequest(req, &body);
            std::string op = body["operation"].get<std::string>();
            const json& matsJson = body["matrices"];

            std::vector<Matrix> matrices;
            matrices.reserve(matsJson.size());
            for (size_t i = 0; i < matsJson.size(); ++i) {
                try {
                    matrices.push_back(parseMatrixOrGenerator(matsJson[i]));
                } catch (const std::exception& e) {
                    return makeCorsResponse({{"success", false}, {"error", "Matrix " + std::to_string(i + 1) + ": " + e.what()}}, 400);
                }
            }

            std::vector<std::string> steps;
            Matrix resMat(1, 1);

            if (op == "add") {
                steps.push_back("Batch ADD across " + std::to_string(matrices.size()) + " matrices.");
                steps.push_back("Verifying all matrices share identical dimensions " +
                    std::to_string(matrices[0].getRows()) + "x" + std::to_string(matrices[0].getCols()) + ".");
                resMat = batchAdd(matrices);
                steps.push_back("Element-wise summation completed: result = M\u2081 + M\u2082 + ... + M\u2099.");
                db.logHistory("Batch Sum (" + std::to_string(matrices.size()) + " matrices)", resMat, userId);

            } else if (op == "multiply") {
                steps.push_back("Batch MULTIPLY (chain product) across " + std::to_string(matrices.size()) + " matrices.");
                steps.push_back("Verifying inner-dimension compatibility for sequential chain M\u2081\u00d7M\u2082\u00d7...\u00d7M\u2099.");
                resMat = batchMultiply(matrices);
                steps.push_back("Chain product M\u2081\u00d7M\u2082\u00d7...\u00d7M\u2099 completed successfully.");
                db.logHistory("Batch Chain Multiply (" + std::to_string(matrices.size()) + " matrices)", resMat, userId);

            } else {
                return makeCorsResponse({{"success", false}, {"error", "Unsupported batch operation: '" + op + "'. Use 'add' or 'multiply'."}}, 400);
            }

            return makeCorsResponse({
                {"success",     true},
                {"operation",   "batch_" + op},
                {"resultType",  "matrix"},
                {"rows",        resMat.getRows()},
                {"cols",        resMat.getCols()},
                {"result",      resMat.getData()},
                {"steps",       steps}
            }, 200);

        } catch (const std::invalid_argument& e) {
            return makeCorsResponse({{"success", false}, {"error", e.what()}}, 400);
        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", std::string("Server error: ") + e.what()}}, 500);
        }
    });

    // ==========================================
    // Endpoint: OPTIONS /api/matrix/pipeline-advanced (CORS preflight)
    // ==========================================
    CROW_ROUTE(app, "/api/matrix/pipeline-advanced").methods("OPTIONS"_method)([](const crow::request&) { return handleCorsOptions(); });

    // ==========================================
    // Endpoint: POST /api/matrix/pipeline-advanced
    // Advanced Multi-Matrix Pipeline with Unary Modifiers & Binary Operators
    // Body: { "matrices": [ { "data": [...], "modifiers": [...] }, ... ], "operators": ["+", "*", ...] }
    // ==========================================
    CROW_ROUTE(app, "/api/matrix/pipeline-advanced").methods("POST"_method)([&db](const crow::request& req) {
        try {
            json body = json::parse(req.body);
            if (!body.contains("matrices") || !body["matrices"].is_array() || body["matrices"].empty()) {
                return makeCorsResponse({{"success", false}, {"error", "'matrices' array is required."}}, 400);
            }

            const json& matsJson = body["matrices"];
            const json operatorsJson = body.value("operators", json::array());

            if (matsJson.size() > 1 && operatorsJson.size() < (matsJson.size() - 1)) {
                return makeCorsResponse({{"success", false}, {"error", "Number of operators must match N-1 matrices."}}, 400);
            }

            int userId = getUserIdFromRequest(req, &body);
            std::vector<std::string> stepsTrace;
            json intermediateArray = json::array();
            std::vector<Matrix> evalMatrices;
            evalMatrices.reserve(matsJson.size());

            // Phase 1: Parse and apply per-matrix unary modifiers
            for (size_t i = 0; i < matsJson.size(); ++i) {
                const auto& matItem = matsJson[i];
                json rawData = matItem.contains("data") ? matItem["data"] : matItem;
                Matrix M;
                try {
                    M = parseMatrixOrGenerator(rawData);
                } catch (const std::exception& e) {
                    return makeCorsResponse({{"success", false}, {"error", "Matrix M" + std::to_string(i + 1) + " parse error: " + e.what()}}, 400);
                }

                std::string matName = "Matrix M" + std::to_string(i + 1);
                stepsTrace.push_back(matName + ": Input loaded (" + std::to_string(M.getRows()) + "x" + std::to_string(M.getCols()) + ")");

                if (matItem.contains("modifiers") && matItem["modifiers"].is_array()) {
                    for (const auto& mod : matItem["modifiers"]) {
                        std::string modType = mod.value("type", "");
                        if (modType == "transpose") {
                            M = M.transpose();
                            stepsTrace.push_back(matName + ": Applied Transpose -> (" + std::to_string(M.getRows()) + "x" + std::to_string(M.getCols()) + ")");
                        } else if (modType == "invert") {
                            if (M.getRows() != M.getCols()) {
                                return makeCorsResponse({{"success", false}, {"error", matName + ": Inverse is only defined for square matrices (" + std::to_string(M.getRows()) + "x" + std::to_string(M.getCols()) + ")."}}, 400);
                            }
                            try {
                                M = M.inverse();
                            } catch (const std::exception& e) {
                                return makeCorsResponse({{"success", false}, {"error", matName + " Invert failed: " + e.what()}}, 400);
                            }
                            stepsTrace.push_back(matName + ": Applied Inverse -> (" + std::to_string(M.getRows()) + "x" + std::to_string(M.getCols()) + ")");
                        } else if (modType == "scale") {
                            double k = mod.value("val", 1.0);
                            M = M * k;
                            stepsTrace.push_back(matName + ": Applied Scalar Scale (k = " + std::to_string(k) + ")");
                        } else if (modType == "power") {
                            int p = mod.value("val", 1);
                            if (M.getRows() != M.getCols()) {
                                return makeCorsResponse({{"success", false}, {"error", matName + ": Power is only defined for square matrices (" + std::to_string(M.getRows()) + "x" + std::to_string(M.getCols()) + ")."}}, 400);
                            }
                            try {
                                M = M.power(p);
                            } catch (const std::exception& e) {
                                return makeCorsResponse({{"success", false}, {"error", matName + " Power failed: " + e.what()}}, 400);
                            }
                            stepsTrace.push_back(matName + ": Applied Matrix Power (p = " + std::to_string(p) + ")");
                        }
                    }
                }

                evalMatrices.push_back(M);
                intermediateArray.push_back({
                    {"step", matName + " (Evaluated)"},
                    {"rows", M.getRows()},
                    {"cols", M.getCols()},
                    {"result", M.getData()}
                });
            }

            // Phase 2: Binary chain evaluation across matrices
            Matrix acc = evalMatrices[0];
            for (size_t i = 0; i < operatorsJson.size(); ++i) {
                std::string op = operatorsJson[i].get<std::string>();
                const Matrix& rhs = evalMatrices[i + 1];
                std::string opLabel;

                if (op == "+" || op == "add") {
                    if (acc.getRows() != rhs.getRows() || acc.getCols() != rhs.getCols()) {
                        return makeCorsResponse({{"success", false}, {"error", "Step " + std::to_string(i + 1) + " (Addition): Dimension mismatch between Accumulator (" + std::to_string(acc.getRows()) + "x" + std::to_string(acc.getCols()) + ") and Matrix M" + std::to_string(i + 2) + " (" + std::to_string(rhs.getRows()) + "x" + std::to_string(rhs.getCols()) + ")."}}, 400);
                    }
                    acc = acc + rhs;
                    opLabel = "Addition [Accumulator + M" + std::to_string(i + 2) + "]";
                } else if (op == "-" || op == "subtract") {
                    if (acc.getRows() != rhs.getRows() || acc.getCols() != rhs.getCols()) {
                        return makeCorsResponse({{"success", false}, {"error", "Step " + std::to_string(i + 1) + " (Subtraction): Dimension mismatch between Accumulator (" + std::to_string(acc.getRows()) + "x" + std::to_string(acc.getCols()) + ") and Matrix M" + std::to_string(i + 2) + " (" + std::to_string(rhs.getRows()) + "x" + std::to_string(rhs.getCols()) + ")."}}, 400);
                    }
                    acc = acc - rhs;
                    opLabel = "Subtraction [Accumulator - M" + std::to_string(i + 2) + "]";
                } else if (op == "*" || op == "multiply") {
                    if (acc.getCols() != rhs.getRows()) {
                        return makeCorsResponse({{"success", false}, {"error", "Step " + std::to_string(i + 1) + " (Multiplication): Inner dimension mismatch between Accumulator (cols=" + std::to_string(acc.getCols()) + ") and Matrix M" + std::to_string(i + 2) + " (rows=" + std::to_string(rhs.getRows()) + ")."}}, 400);
                    }
                    acc = acc * rhs;
                    opLabel = "Multiplication [Accumulator * M" + std::to_string(i + 2) + "]";
                } else if (op == ".*" || op == "hadamard") {
                    if (acc.getRows() != rhs.getRows() || acc.getCols() != rhs.getCols()) {
                        return makeCorsResponse({{"success", false}, {"error", "Step " + std::to_string(i + 1) + " (Hadamard Product): Dimension mismatch between Accumulator (" + std::to_string(acc.getRows()) + "x" + std::to_string(acc.getCols()) + ") and Matrix M" + std::to_string(i + 2) + " (" + std::to_string(rhs.getRows()) + "x" + std::to_string(rhs.getCols()) + ")."}}, 400);
                    }
                    acc = acc.hadamard(rhs);
                    opLabel = "Hadamard Product [Accumulator .* M" + std::to_string(i + 2) + "]";
                } else if (op == "x_kron" || op == "kronecker") {
                    acc = acc.kronecker(rhs);
                    opLabel = "Kronecker Tensor Product [Accumulator \u2297 M" + std::to_string(i + 2) + "]";
                } else {
                    return makeCorsResponse({{"success", false}, {"error", "Step " + std::to_string(i + 1) + ": Unsupported binary operator '" + op + "'."}}, 400);
                }

                stepsTrace.push_back("Step " + std::to_string(i + 1) + ": " + opLabel + " -> (" + std::to_string(acc.getRows()) + "x" + std::to_string(acc.getCols()) + ")");
                intermediateArray.push_back({
                    {"step", "Step " + std::to_string(i + 1) + ": " + opLabel},
                    {"rows", acc.getRows()},
                    {"cols", acc.getCols()},
                    {"result", acc.getData()}
                });
            }

            db.logHistory("Advanced Pipeline (" + std::to_string(evalMatrices.size()) + " matrices)", acc, userId);

            return makeCorsResponse({
                {"success",              true},
                {"operation",            "pipeline_advanced"},
                {"resultType",           "matrix"},
                {"rows",                 acc.getRows()},
                {"cols",                 acc.getCols()},
                {"result",               acc.getData()},
                {"steps",                stepsTrace},
                {"intermediateMatrices", intermediateArray}
            }, 200);

        } catch (const std::exception& e) {
            return makeCorsResponse({{"success", false}, {"error", std::string("Pipeline error: ") + e.what()}}, 500);
        }
    });

    int port = 18080;
    if (const char* env_p = std::getenv("PORT")) {
        try {
            port = std::stoi(env_p);
        } catch (...) {
            port = 18080;
        }
    }

    std::cout << "Starting Matrix Operations Server on http://0.0.0.0:" << port << " ...\n";
    app.bindaddr("0.0.0.0").port(port).multithreaded().run();

    return 0;
}
