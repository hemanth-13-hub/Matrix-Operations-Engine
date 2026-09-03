<div align="center">
  
# 🧮 Matrix Operations Engine
**A High-Performance Linear Algebra Web Calculator powered by a C++ Backend.**

![C++](https://img.shields.io/badge/C++17-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white)
![JavaScript](https://img.shields.io/badge/JavaScript-F7DF1E?style=for-the-badge&logo=javascript&logoColor=black)
![SQLite](https://img.shields.io/badge/SQLite-07405E?style=for-the-badge&logo=sqlite&logoColor=white)
![Docker](https://img.shields.io/badge/Docker-2496ED?style=for-the-badge&logo=docker&logoColor=white)

</div>

## 📌 Overview
The **Matrix Operations Engine** is a full-stack web application designed to solve complex linear algebra and discrete mathematics instantly. By offloading heavy mathematical computations to a lightning-fast C++ backend, it guarantees execution speed, 100% accuracy, and memory efficiency for matrices of any custom dimension. 

Whether you are calculating simple arithmetic, finding the determinant of a large matrix, or computing Boolean logic for discrete math, this engine provides a seamless, interactive, and responsive web interface to get the job done without server crashes or dimension mismatch errors.

---

## ✨ Key Features
* **🚀 Lightning-Fast C++ Engine:** Core mathematical logic written in C++ for optimal memory management and execution speed.
* **🎛️ Dynamic Web Workspace:** Interactive HTML/JS frontend allowing users to generate custom n × m matrices on the fly.
* **🛡️ Mathematical Validation:** Strict algorithmic gatekeeping prevents dimension mismatches and invalid calculations (e.g., inverting a matrix with a determinant of 0).
* **🌓 Theme Customization:** Beautiful UI with integrated Dark/Light modes.
* **💾 History & Data Persistence:** Local SQLite database integration to securely track user sessions and calculation history.
* **☁️ Cloud-Ready:** Pre-configured `Dockerfile` for seamless deployment to modern cloud hosting platforms.

---

## 🧮 Supported Operations

### 1. Standard Arithmetic
* **Addition:** A + B
* **Subtraction:** A - B
* **Scalar Operations:** Multiplies a matrix by a single numerical value.

### 2. Advanced Linear Algebra
* **Multiplication:** Computes the dot product resulting in A × B.
* **Transpose:** Flips the matrix over its diagonal (A^T).
* **Determinant:** Calculates the scalar value det(A) for square matrices.
* **Inverse:** Computes A^-1 using advanced mathematical algorithms.

### 3. Boolean Operations (Discrete Math)
* **Boolean AND:** A ∧ B 
* **Boolean OR:** A ∨ B 
* **Boolean XOR:** A ⊕ B 

---

## 🛠️ Technical Architecture & Tech Stack

* **Frontend:** HTML5, CSS3, Vanilla JavaScript
* **Backend:** C++17 using the **Crow C++ Microframework** for REST API routing.
* **Database:** SQLite3 for persistent data storage.
* **Containerization:** Docker
* **Networking/Testing:** ngrok (for local tunneling)

---

## 🚀 Getting Started (Local Development)

### Prerequisites
* A C++17 compiler (e.g., `g++` or MSVC)
* Windows PowerShell or Linux Terminal

### 1. Clone the Repository
```bash
git clone <your-repository-url>
cd Matrix-Operations-Engine
