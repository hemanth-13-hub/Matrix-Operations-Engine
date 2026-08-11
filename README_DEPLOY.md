# 🚀 24/7 Cloud Deployment Guide for C++ Matrix Operations Engine

This guide walks you through deploying your C++ Crow & SQLite Matrix Engine to the cloud for free 24/7 hosting using **Render.com** or **Railway.app**.

---

## 📌 Step 1: Push Container & Code Updates to GitHub

Open your terminal in `d:\MATRIX OPERATIONS` and run:

```powershell
# 1. Stage the new Dockerfile, server.cpp, and deploy instructions
git add Dockerfile .dockerignore server.cpp README_DEPLOY.md

# 2. Commit the changes
git commit -m "Add Docker containerization and cloud PORT support for 24/7 deployment"

# 3. Push to your GitHub repository
git push origin main
```

---

## 🌐 Option A: Deploying on Render.com (Recommended Free Hosting)

1. **Sign Up / Log In**: Go to [Render.com](https://render.com) and connect your GitHub account.
2. **Create Web Service**: Click **New +** → **Web Service**.
3. **Select Repository**: Choose your repository: `hemanth-13-hub/Matrix-Operations-Engine`.
4. **Configure Settings**:
   - **Name**: `matrix-operations-engine` (or any custom name)
   - **Language / Environment**: `Docker` (Render automatically detects your `Dockerfile`)
   - **Region**: Choose the closest location (e.g., Oregon, Frankfurt, Singapore)
   - **Branch**: `main`
   - **Instance Type**: `Free`
5. **Deploy**: Click **Create Web Service**.
   - Render will build your Docker container, compile the C++ binary using `g++`, set `$PORT` automatically, and give you a live URL like `https://matrix-operations-engine.onrender.com`.

---

## 🚂 Option B: Deploying on Railway.app

1. **Sign Up / Log In**: Go to [Railway.app](https://railway.app) and log in with GitHub.
2. **New Project**: Click **New Project** → **Deploy from GitHub repo**.
3. **Select Repository**: Pick `hemanth-13-hub/Matrix-Operations-Engine`.
4. **Automatic Detection**: Railway automatically detects `Dockerfile` and builds the C++ server.
5. **Expose Public Domain**:
   - Go to your service **Settings** → **Networking** → **Generate Domain**.
   - Your C++ Matrix Engine will be live at `https://matrix-operations-engine.up.railway.app`.

---

## 🧪 Verifying Your Live Cloud Server

Once deployed, visit your live URL in any web browser. You will see:
- Full Web UI served dynamically by the embedded Crow web server.
- Real-time C++ matrix computations (Linear Algebra, N-Matrix Pipelines, Boolean operations).
- SQLite user authentication & history tracking.
