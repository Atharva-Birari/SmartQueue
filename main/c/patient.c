/**
 * ============================================================================
 * FILE: patient.c
 * PROJECT: Hospital Management System (HMS) - WebAssembly Core
 * PURPOSE: Implementation of patient creation, memory management,
 *          status representation, and JSON serialization.
 * ============================================================================
 *
 * ACADEMIC CONCEPTS COVERED:
 * 1. Dynamic Memory Allocation (Heap vs Stack)
 *    - Stack memory is automatically cleaned up when a function returns.
 *      Therefore, local stack variables cannot be safely returned by address!
 *    - Heap memory allocated via malloc() persists beyond the function call
 *      until explicitly released using free().
 * 2. Pointer Arithmetic and Dereferencing (-> operator)
 *    - The arrow operator (patient->name) is shorthand for (*patient).name,
 *      which dereferences the pointer to access the struct's member variable.
 * 3. String Manipulation & Buffer Safety
 *    - C strings are null-terminated character arrays ('\0').
 *    - Using strncpy() and explicit null-termination prevents buffer overruns
 *      and memory corruption.
 * 4. Safe String Formatting (snprintf)
 *    - Unlike sprintf(), snprintf() takes a maximum buffer size, preventing
 *      catastrophic buffer overflow exploits.
 * ============================================================================
 */

#include <stdio.h>   /* Standard I/O operations (snprintf) */
#include <stdlib.h>  /* Dynamic memory allocation (malloc, free) */
#include <string.h>  /* String manipulation functions (strncpy, strlen) */
#include "patient.h" /* Patient struct and function prototypes */

/**
 * ============================================================================
 * FUNCTION: create_patient
 * ============================================================================
 * CONCEPT: Dynamic Memory Allocation (malloc)
 *
 * Why malloc()?
 * If we declared "Patient new_patient;" inside this function, it would be
 * allocated on the call stack. Once create_patient() finishes and returns,
 * that stack frame is popped, and any pointer to new_patient would become
 * a "dangling pointer" pointing to invalid/garbage memory!
 *
 * By using malloc(), the operating system (or WebAssembly runtime) reserves
 * a block of bytes from the HEAP segment. Heap allocations remain valid and
 * accessible until free() is explicitly called.
 *
 * Steps:
 * 1. Request sizeof(Patient) bytes from the heap.
 * 2. Validate that malloc succeeded (check for NULL).
 * 3. Copy scalar values directly (token, age, status).
 * 4. Safely copy strings using strncpy() and enforce null-termination.
 * 5. Return the heap pointer.
 * ============================================================================
 */
Patient* create_patient(int token, const char* name, int age, const char* phone, const char* department) {
    /* Step 1: Allocate memory on the heap for a single Patient struct.
     * sizeof(Patient) calculates the exact size in bytes required for the struct,
     * accounting for member alignment and padding. */
    Patient* patient = (Patient*)malloc(sizeof(Patient));

    /* Step 2: Error handling - malloc returns NULL if system is out of memory.
     * Always check pointer validity before dereferencing to prevent segmentation faults! */
    if (patient == NULL) {
        return NULL;
    }

    /* Step 3: Initialize scalar fields */
    patient->token_number = token;
    patient->age = age;
    patient->status = STATUS_WAITING; /* New patients always start in WAITING status */

    /* Step 4: Safely copy string data into fixed-size member arrays.
     * strncpy(destination, source, max_count) copies up to max_count characters.
     * We subtract 1 from the array size to guarantee room for the null-terminator '\0'.
     * Then we explicitly set the last byte to '\0' to protect against strings
     * that exceed the array capacity. */
    if (name != NULL) {
        strncpy(patient->name, name, sizeof(patient->name) - 1);
        patient->name[sizeof(patient->name) - 1] = '\0';
    } else {
        patient->name[0] = '\0'; /* Fallback to empty string if NULL was passed */
    }

    if (phone != NULL) {
        strncpy(patient->phone, phone, sizeof(patient->phone) - 1);
        patient->phone[sizeof(patient->phone) - 1] = '\0';
    } else {
        patient->phone[0] = '\0';
    }

    if (department != NULL) {
        strncpy(patient->department, department, sizeof(patient->department) - 1);
        patient->department[sizeof(patient->department) - 1] = '\0';
    } else {
        patient->department[0] = '\0';
    }

    /* Step 5: Return the pointer to our freshly minted heap object */
    return patient;
}

/**
 * ============================================================================
 * FUNCTION: free_patient
 * ============================================================================
 * CONCEPT: Manual Memory Deallocation (free)
 *
 * In languages like C, there is no automatic garbage collector (unlike Java
 * or JavaScript). Every single block of memory obtained via malloc() MUST
 * be explicitly released using free().
 *
 * What happens if we don't free?
 * -> "Memory Leak": The memory remains reserved even when no longer needed.
 *    In long-running server processes or WebAssembly web applications, memory
 *    leaks gradually consume all available RAM until the system crashes.
 *
 * What is a "Dangling Pointer"?
 * -> After free(patient), the pointer variable still contains the old address,
 *    but that memory no longer belongs to us! It is good practice to never
 *    dereference a pointer after freeing it.
 * ============================================================================
 */
void free_patient(Patient* patient) {
    /* Defensive check: Calling free(NULL) is technically safe in standard C,
     * but an explicit check reinforces clean programming discipline. */
    if (patient != NULL) {
        /* Release the allocated heap block */
        free(patient);
    }
}

/**
 * ============================================================================
 * FUNCTION: get_status_string
 * ============================================================================
 * CONCEPT: Enums to String Mapping & String Literals
 *
 * String literals (e.g. "Waiting") are stored in the read-only data section
 * (.rodata) of the program binary. They have static storage duration, meaning
 * they exist for the entire lifetime of the program.
 *
 * Therefore, returning a "const char*" pointing to a string literal is completely
 * safe and does NOT require dynamic allocation or deallocation.
 * ============================================================================
 */
const char* get_status_string(PatientStatus status) {
    switch (status) {
        case STATUS_WAITING:
            return "Waiting";
        case STATUS_CALLED:
            return "Called";
        case STATUS_COMPLETED:
            return "Completed";
        default:
            return "Unknown";
    }
}

/**
 * ============================================================================
 * FUNCTION: patient_to_json
 * ============================================================================
 * CONCEPT: String Formatting, Buffer Overflows & JSON Serialization
 *
 * This function serializes a Patient struct into standard JSON format:
 * {"token":1,"name":"John","age":30,"phone":"1234567890","department":"General Medicine","status":0,"statusText":"Waiting"}
 *
 * Why snprintf() instead of sprintf()?
 * - sprintf() blindly writes bytes into memory without knowing how large
 *   the destination buffer is. If the formatted output exceeds the buffer,
 *   it overshoots and overwrites adjacent memory (buffer overflow).
 * - snprintf() accepts the maximum buffer size (buffer_size) and guarantees
 *   that no more than (buffer_size - 1) bytes are written, plus a terminating '\0'.
 * ============================================================================
 */
void patient_to_json(const Patient* patient, char* buffer, int buffer_size) {
    /* Validate input pointers and buffer capacity */
    if (patient == NULL || buffer == NULL || buffer_size <= 0) {
        if (buffer != NULL && buffer_size > 0) {
            buffer[0] = '\0'; /* Safe fallback */
        }
        return;
    }

    /* Obtain the status text (e.g., "Waiting", "Called", "Completed") */
    const char* status_text = get_status_string(patient->status);

    /* Format struct members into standard JSON key-value pairs */
    snprintf(buffer, buffer_size,
        "{\"token\":%d,\"name\":\"%s\",\"age\":%d,\"phone\":\"%s\",\"department\":\"%s\",\"status\":%d,\"statusText\":\"%s\"}",
        patient->token_number,
        patient->name,
        patient->age,
        patient->phone,
        patient->department,
        (int)patient->status,
        status_text
    );
}
