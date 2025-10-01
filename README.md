# MaaS - Meshing as a Service

MaaS is a web application to convert 3D surface meshes, in the form of .obj files, to volumetric meshes in the form of .vtu files. 

## Overview

MaaS transforms input surface meshes (OBJ files) into volumetric tetrahedral meshes suitable for finite element analysis (FEA), computational fluid dynamics (CFD), and other numerical simulations. The service generates VTU (VTK Unstructured Grid) files that are widely compatible with simulation software like ParaView, FEniCS, and ANSYS.

### Architecture
```
┌─────────────────┐    ┌─────────────────┐    ┌─────────────────┐
│   Web Frontend  │    │   Python API    │    │  C++ Mesh Core  │
│   (TypeScript)  │───▶│   (AWS Lambda)  │───▶│ (Isosurface +   │
│                 │    │                 │    │  Volume Gen)    │
└─────────────────┘    └─────────────────┘    └─────────────────┘
        │                       │                       │
        ▼                       ▼                       ▼
   File Upload              API Gateway            VTU Output
```

## Components
/api - FastAPI with AWS Lambda integration for cloud deployment
/mesh_service - Core C++ mesh processing engine with:
/web - TypeScript frontend for file upload, viewing, and job management

## Features
- Surface-to-Volume Conversion: Converts OBJ surface meshes to tetrahedral volume meshes
- Isosurface Generation: Creates intermediate surface representations for robust processing
- Mesh Optimization: Pruning and warping algorithms for quality improvement
- VTU Export: Industry-standard format compatible with major simulation tools
- Cloud-Ready: AWS Lambda deployment with scalable infrastructure
- Web Interface: Simple drag-and-drop file upload with progress tracking

## Quick Start

### Prerequisites
- CMake 3.10+
- C++23 compatible compiler (GCC 13+, Clang 16+)
- Python 3.17+ (for API)
- Node.js 16+ (for frontend)

### Local Development
Build the mesh service:
   ```bash
   mkdir build && cd build
   cmake ..
   make -j$(nproc)
   ```
Run the API:
   ```bash
   cd api
   pip install -r requirements.txt
   python app.py
   ```
Start the frontend:
   ```bash
   cd api/web
   npm install
   npm start
   ```

### Usage
Upload an OBJ file through the web interface
The service processes the surface mesh and generates a volumetric representation
Download the resulting VTU file for use in your simulation software

The mesh processing pipeline uses:
- Bounding Volume Hierarchy (BVH) for efficient spatial queries
- Mesh quality optimization including vertex smoothing and element pruning

Output VTU files contain:
- Tetrahedral elements with connectivity information
- Node coordinates in 3D space
- Element quality metrics

Testing
```bash
cd build
ctest --output-on-failure
```
Cloud Deployment
The project includes AWS CloudFormation templates for serverless deployment:
```bash
cd api
./build_and_upload.sh
```

## Author
Akash Piya
