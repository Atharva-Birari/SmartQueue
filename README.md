# 🏥 Hospital Management System with Smart Queue Management

A web-based Hospital Management System designed to simplify patient registration, appointment booking, and hospital queue management using **C, WebAssembly (WASM), HTML, CSS, and JavaScript**.

The project demonstrates how traditional C programming and data structures can be integrated with modern web technologies using WebAssembly to create an interactive browser-based application.

---

## 📌 Project Overview

Managing patient appointments and queues manually can be time-consuming and inefficient. This project aims to provide a simple digital solution that helps manage patient registration, appointment tokens, and doctor-side queue operations.

The system uses **C as its core logic engine**, implementing queue management using fundamental data structures. The C code is compiled into WebAssembly using Emscripten, allowing it to execute directly inside a web browser.

The frontend provides an intuitive dashboard for patients and doctors to interact with the system.

## 🎯 Objectives

- Develop a browser-based hospital management application.
- Implement patient registration and appointment booking.
- Generate unique tokens for registered patients.
- Implement FIFO-based queue management using C.
- Demonstrate linked lists, structures, pointers, and dynamic memory allocation.
- Integrate C with JavaScript using WebAssembly.
- Provide separate patient and doctor dashboards.
- Understand how WebAssembly enables native languages to run on the web.

## 🛠️ Technologies Used

| Technology | Purpose |
|---|---|
| C | Core logic and queue management |
| WebAssembly (WASM) | Execute compiled C code in the browser |
| Emscripten | Compile C code into WebAssembly |
| HTML5 | Frontend structure |
| CSS3 | Styling and responsive layout |
| JavaScript | Frontend interactions and WASM integration |
| LocalStorage | Browser-based data persistence |

## ✨ Features

### 👤 Patient Dashboard

- Patient registration.
- Appointment booking.
- Automatic token generation.
- Department selection.
- Queue position tracking.
- Appointment status tracking.

### 👨‍⚕️ Doctor Dashboard

- View registered patients.
- View waiting patients.
- View currently serving patient.
- Call the next patient.
- Mark appointments as completed.
- View queue statistics.
- Reset queue.

### ⚙️ Smart Queue Management

The queue management system is implemented in C using the FIFO (First In, First Out) principle.

Key functionalities:

- Add patients to the queue.
- Generate appointment tokens.
- Maintain patient ordering.
- Retrieve the next patient.
- Update queue positions.
- Track appointment statuses.
- Handle empty queues.
- Manage memory dynamically.

## 🧠 C Programming Concepts Demonstrated

This project demonstrates important concepts of C programming:

- Structures (`struct`)
- Pointers
- Functions
- Arrays
- Linked Lists
- Dynamic Memory Allocation (`malloc`, `free`)
- Queue Data Structure
- Modular Programming
- Header Files and Source Files

## 🏗️ System Architecture

The application follows a simple architecture:

```text
       USER
        |
        v
   HTML + CSS
        |
        v
    JavaScript
        |
        v
  WebAssembly (WASM)
        |
        v
      C CODE
        |
        v
 QUEUE MANAGEMENT
        |
        v
 Patient & Queue Data
```

### How WebAssembly Works in This Project

1. The queue management logic is written in C.
2. Emscripten compiles the C source files into WebAssembly.
3. The generated JavaScript loader loads the `.wasm` module.
4. JavaScript communicates with exported C functions.
5. C processes queue operations and returns results.
6. JavaScript updates the frontend based on those results.

This approach allows the application to use C for its core computational logic while maintaining a modern web interface.

## 📂 Project Structure

```text
HospitalManagementSystem/
│
├── index.html
│
├── css/
│   └── style.css
│
├── js/
│   ├── app.js
│   ├── wasm.js
│   └── storage.js
│
├── c/
│   ├── patient.h
│   ├── patient.c
│   ├── queue.h
│   ├── queue.c
│   └── wasm_bridge.c
│
├── wasm/
│   ├── hospital.js
│   └── hospital.wasm
│
├── README.md
└── build.sh
```

*Note: The actual folder structure may vary depending on the implementation.*

## 💻 Installation and Setup

### Prerequisites

Make sure you have the following installed:

- Git
- Visual Studio Code (or another code editor)
- Emscripten SDK
- A modern web browser
- Python (optional, for running a local HTTP server)

### 1. Clone the Repository

```bash
git clone <YOUR_REPOSITORY_URL>
```

Navigate into the project directory:

```bash
cd HospitalManagementSystem
```

### 2. Configure Emscripten

If Emscripten is not activated, navigate to your Emscripten SDK directory.

On Windows PowerShell:

```powershell
.\emsdk.bat activate latest
```

Activate the environment in your terminal session:

```powershell
.\emsdk_env.bat
```

Verify the installation:

```bash
emcc --version
```

### 3. Compile C Code into WebAssembly

Compile the C source files using Emscripten.

Example:

```bash
emcc c/patient.c c/queue.c c/wasm_bridge.c \
-o wasm/hospital.js \
-s EXPORTED_FUNCTIONS="['_add_patient','_call_next_patient','_complete_patient','_reset_queue']" \
-s EXPORTED_RUNTIME_METHODS="['ccall','cwrap']" \
-s ALLOW_MEMORY_GROWTH=1
```

The build process generates:

- `hospital.js` – JavaScript loader and runtime glue.
- `hospital.wasm` – Compiled WebAssembly module.

*The exported function names and build flags must match the actual C implementation.*

### 4. Run the Application

WebAssembly files should be served through a local HTTP server rather than opened directly using `file://`.

Using Python:

```bash
python -m http.server 8000
```

Open your browser and navigate to:

```text
http://localhost:8000
```

## 🧪 Testing

The following scenarios should be tested:

| Test Case | Expected Result |
|---|---|
| Register a patient | Patient registered successfully |
| Book an appointment | Unique token generated |
| Register multiple patients | Patients added in order |
| Call next patient | First waiting patient is called |
| Complete appointment | Patient marked completed |
| Check queue position | Correct position displayed |
| Empty queue | Appropriate message displayed |
| Reset queue | Queue cleared after confirmation |
| Refresh browser | Saved demo records restored |

## 🔮 Future Improvements

Possible enhancements include:

- Database integration using SQLite or SQL.
- Secure user authentication.
- Doctor and administrator accounts.
- Multiple hospital departments.
- Appointment scheduling.
- Real-time queue notifications.
- Estimated waiting time calculations.
- Patient history management.
- Backend API integration.

## ⚠️ Project Disclaimer

This project is developed for educational and academic demonstration purposes.

It is not intended to replace a real hospital management system. It does not provide clinical decision-making, production-grade security, or real patient record management.

Only fictional patient information should be used during demonstrations.

## 👨‍💻 Author

**Developed as an academic project to explore the integration of C programming, data structures, and WebAssembly with modern web technologies.**

---

⭐ If you find this project interesting, consider giving the repository a star!

**Built with C ❤️ WebAssembly**