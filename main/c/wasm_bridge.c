/**
 * ============================================================================
 * FILE: wasm_bridge.c
 * PROJECT: Hospital Management System (HMS) - WebAssembly Core
 * PURPOSE: WebAssembly (WASM) Bridge Interface using Emscripten.
 *          Exports C functions to the JavaScript runtime environment.
 * ============================================================================
 *
 * ACADEMIC CONCEPTS MASTERCLASS:
 * 1. What is WebAssembly (WASM)?
 *    - WebAssembly is a low-level, high-performance binary code format that
 *      runs inside modern web browsers at near-native execution speed.
 *    - It enables code written in C, C++, or Rust to execute securely in the
 *      browser alongside JavaScript.
 *
 * 2. Role of the Emscripten Compiler (emcc):
 *    - Emscripten compiles standard C source code into a `.wasm` binary module
 *      and generates JavaScript "glue" code that handles loading, memory
 *      management, and function wrapping.
 *
 * 3. The EMSCRIPTEN_KEEPALIVE Macro:
 *    - In C compilation, the compiler and linker perform "dead-code elimination"
 *      (tree-shaking) to remove any functions that aren't called by main().
 *    - Since our C library is called externally from JavaScript, the linker
 *      might assume these functions are unused and strip them away!
 *    - `EMSCRIPTEN_KEEPALIVE` instructs the compiler to retain the function in
 *      the WebAssembly exports table, making it callable from JavaScript.
 *
 * 4. Interoperability & Data Marshaling (JS <-> C):
 *    - Primitives: Integers (`int`) and floats pass directly with zero overhead.
 *    - Strings: JavaScript strings cannot be passed directly into C memory!
 *      Emscripten copies JS UTF-16 strings into WASM's linear memory as
 *      null-terminated UTF-8 byte arrays (`const char*`).
 *    - Returning Strings: When C returns `const char*`, it is returning a
 *      32-bit pointer (an offset in WASM linear memory). JavaScript reads this
 *      using `UTF8ToString(pointer)`.
 *
 * 5. Static Global State & Lazy Initialization (ensure_init):
 *    - The `static PatientQueue hospital_queue` is allocated in the WASM data
 *      segment and persists across all function invocations.
 *    - `ensure_init()` guarantees the queue is initialized exactly once upon
 *      the first operation without requiring manual startup from JS.
 * ============================================================================
 */

#include <emscripten.h> /* Emscripten WebAssembly definitions & macros */
#include "patient.h"    /* Patient data structures & types */
#include "queue.h"      /* Queue data structures & algorithms */

/* ==========================================================================
 * GLOBAL APPLICATION STATE:
 *
 * 'static' limits the scope of these variables to this translation unit (.c file),
 * enforcing encapsulation and preventing symbol pollution.
 * ========================================================================== */
static PatientQueue hospital_queue; /* Persistent hospital queue instance */
static int initialized = 0;         /* Flag: 0 = uninitialized, 1 = ready */

/**
 * ensure_init:
 * Helper function implementing the "Lazy Initialization" design pattern.
 * Checks whether the hospital queue has been initialized; if not, it runs
 * queue_init() once and flips the initialized flag.
 */
static void ensure_init(void) {
    if (!initialized) {
        queue_init(&hospital_queue);
        initialized = 1;
    }
}

/* ==========================================================================
 * EXPORTED WEBASSEMBLY FUNCTIONS:
 *
 * Each function is annotated with EMSCRIPTEN_KEEPALIVE so Emscripten preserves
 * it in the WebAssembly export table.
 *
 * JavaScript Calling Example:
 * const addPatient = Module.cwrap('add_patient', 'number', ['string', 'number', 'string', 'string']);
 * const token = addPatient("Jane Doe", 28, "9876543210", "Cardiology");
 * ========================================================================== */

/**
 * 1. add_patient:
 * Enqueues a new patient into the hospital queue.
 *
 * @param name       Patient full name.
 * @param age        Patient age in years.
 * @param phone      Contact number.
 * @param department Medical department.
 * @return int The newly assigned token number (1, 2, 3...), or -1 on error.
 */
EMSCRIPTEN_KEEPALIVE
int add_patient(const char* name, int age, const char* phone, const char* department) {
    ensure_init();
    return queue_add_patient(&hospital_queue, name, age, phone, department);
}

/**
 * 2. get_next_patient_json:
 * Retrieves a JSON string of the patient currently at the front of the queue
 * (the next person waiting to be called).
 *
 * @return const char* Pointer to JSON string in WASM linear memory, or "{}" if empty.
 */
EMSCRIPTEN_KEEPALIVE
const char* get_next_patient_json(void) {
    ensure_init();
    return queue_get_next_patient_json(&hospital_queue);
}

/**
 * 3. call_next_patient:
 * Calls the next waiting patient into the doctor's cabin (FIFO Dequeue).
 *
 * @return int Token of the called patient.
 *             -1 if queue is empty.
 *             -2 if doctor is already attending another patient.
 */
EMSCRIPTEN_KEEPALIVE
int call_next_patient(void) {
    ensure_init();
    return queue_call_next(&hospital_queue);
}

/**
 * 4. complete_current_patient:
 * Marks the active consultation as complete and archives the patient record.
 *
 * @return int Token of the completed patient, or -1 if no patient was active.
 */
EMSCRIPTEN_KEEPALIVE
int complete_current_patient(void) {
    ensure_init();
    return queue_complete_current(&hospital_queue);
}

/**
 * 5. get_queue_position:
 * Calculates the current line position for a patient holding the specified token.
 *
 * @param token Patient's token number.
 * @return int
 *          0  : Currently being served.
 *         >0  : Position in waiting line (1 = next up).
 *         -2  : Completed.
 *         -1  : Not found.
 */
EMSCRIPTEN_KEEPALIVE
int get_queue_position(int token) {
    ensure_init();
    return queue_get_position(&hospital_queue, token);
}

/**
 * 6. get_waiting_count:
 * Returns the total count of patients currently waiting in line.
 *
 * @return int Number of waiting patients.
 */
EMSCRIPTEN_KEEPALIVE
int get_waiting_count(void) {
    ensure_init();
    return queue_get_waiting_count(&hospital_queue);
}

/**
 * 7. get_completed_count:
 * Returns the total count of patients who have finished consultations.
 *
 * @return int Number of completed patients.
 */
EMSCRIPTEN_KEEPALIVE
int get_completed_count(void) {
    ensure_init();
    return queue_get_completed_count(&hospital_queue);
}

/**
 * 8. get_total_count:
 * Returns the cumulative count of all patients registered today.
 *
 * @return int Total patient count.
 */
EMSCRIPTEN_KEEPALIVE
int get_total_count(void) {
    ensure_init();
    return queue_get_total_count(&hospital_queue);
}

/**
 * 9. get_all_patients_json:
 * Serializes all active, waiting, and completed patients into a single JSON array string.
 *
 * JavaScript Example:
 * const jsonStr = UTF8ToString(Module._get_all_patients_json());
 * const patients = JSON.parse(jsonStr);
 *
 * @return const char* Pointer to serialized JSON array string.
 */
EMSCRIPTEN_KEEPALIVE
const char* get_all_patients_json(void) {
    ensure_init();
    return queue_get_all_patients_json(&hospital_queue);
}

/**
 * 10. get_patient_info:
 * Retrieves full details for a single patient by token number in JSON format.
 *
 * @param token Patient's token ID.
 * @return const char* Pointer to serialized JSON object string, or "{}" if not found.
 */
EMSCRIPTEN_KEEPALIVE
const char* get_patient_info(int token) {
    ensure_init();
    return queue_get_patient_info_json(&hospital_queue, token);
}

/**
 * 11. reset_queue:
 * Deallocates all dynamic nodes and patients from heap memory, resets all counters,
 * and resets initialization state.
 */
EMSCRIPTEN_KEEPALIVE
void reset_queue(void) {
    ensure_init();
    queue_reset(&hospital_queue);
    initialized = 0; /* Reset flag so ensure_init re-initializes on next call */
}

/**
 * 12. restore_patient:
 * Restores a patient record with an explicit token and status.
 * Used to hydrate the C WebAssembly state from browser localStorage or database.
 *
 * @param name       Patient name.
 * @param age        Patient age.
 * @param phone      Contact phone.
 * @param department Hospital department.
 * @param status     PatientStatus enum integer (0=Waiting, 1=Called, 2=Completed).
 * @param token      Explicit token number.
 * @return int Restored token number, or -1 on error.
 */
EMSCRIPTEN_KEEPALIVE
int restore_patient(const char* name, int age, const char* phone, const char* department, int status, int token) {
    ensure_init();
    return queue_restore_patient(&hospital_queue, name, age, phone, department, status, token);
}
