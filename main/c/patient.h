/**
 * ============================================================================
 * FILE: patient.h
 * PROJECT: Hospital Management System (HMS) - WebAssembly Core
 * PURPOSE: Header file declaring the Patient data structures, enumeration
 *          types, and function prototypes for patient management.
 * ============================================================================
 *
 * ACADEMIC CONCEPTS COVERED:
 * 1. Header Guards (#ifndef, #define, #endif)
 *    - Prevents "double inclusion" errors during compilation.
 * 2. Enumeration Types (enum)
 *    - Creates human-readable named integer constants for status states.
 * 3. Type Definitions (typedef)
 *    - Creates intuitive aliases for complex types, avoiding repetitive
 *      "struct" and "enum" keywords throughout the code.
 * 4. Composite Data Structures (struct)
 *    - Groups heterogeneous data elements (integers, strings, enums) under
 *      a unified entity in contiguous memory.
 * 5. Function Prototypes (Declarations)
 *    - Informs the C compiler about function signatures (name, parameters,
 *      return types) prior to their actual definitions in patient.c.
 * 6. Pointers and Const-Correctness
 *    - Passing addresses to avoid copying overhead, using 'const' to protect
 *      read-only input buffers and strings.
 * ============================================================================
 */

#ifndef PATIENT_H
#define PATIENT_H

/* ==========================================================================
 * 1. ENUMERATION: PatientStatus
 * ==========================================================================
 * An 'enum' (enumeration) defines a user-defined data type consisting of a
 * set of named integer constants.
 *
 * Why use an enum?
 * - Code Readability: Using 'STATUS_WAITING' is significantly clearer than
 *   magic numbers like 0, 1, or 2.
 * - Type Safety: Restricts the valid states of an appointment to a defined set.
 *
 * Values:
 * - STATUS_WAITING   (0) : Patient is registered and waiting in the queue.
 * - STATUS_CALLED    (1) : Patient has been called to the doctor's cabin.
 * - STATUS_COMPLETED (2) : Consultation is finished and prescription is done.
 * ========================================================================== */
typedef enum {
    STATUS_WAITING = 0,    /* Patient is currently in line (waiting in queue) */
    STATUS_CALLED = 1,     /* Patient is currently being attended by the doctor */
    STATUS_COMPLETED = 2   /* Consultation has concluded */
} PatientStatus;

/* ==========================================================================
 * 2. STRUCTURE: Patient
 * ==========================================================================
 * A 'struct' is a user-defined composite data type in C that enables grouping
 * multiple variables of different data types together under a single name.
 *
 * Memory Layout:
 * The struct fields are allocated contiguously in memory.
 * - token_number : Unique identifier for queue sequencing (int -> 4 bytes).
 * - name         : Patient full name (char array -> 50 bytes).
 * - age          : Patient age in years (int -> 4 bytes).
 * - phone        : Contact phone number (char array -> 15 bytes).
 * - department   : Medical specialty/department (char array -> 30 bytes).
 * - status       : Current appointment status (PatientStatus enum -> 4 bytes).
 *
 * The 'typedef' keyword allows us to refer to this type simply as 'Patient'
 * rather than having to type 'struct Patient' everywhere in our code.
 * ========================================================================== */
typedef struct {
    int token_number;        /* Unique token assigned to the patient (1, 2, 3...) */
    char name[50];           /* Fixed-size character array for patient's full name */
    int age;                 /* Patient's age in years */
    char phone[15];          /* Contact telephone/mobile number string */
    char department[30];     /* Hospital department (e.g., "Cardiology", "General") */
    PatientStatus status;    /* Current operational status (Waiting, Called, Completed) */
} Patient;

/* ==========================================================================
 * 3. FUNCTION PROTOTYPES (DECLARATIONS)
 * ==========================================================================
 * In C, a function prototype tells the compiler:
 * - The function's return type
 * - The function's name
 * - The types, order, and names of its parameters
 *
 * This allows other files (like queue.c and wasm_bridge.c) to safely call
 * these functions after including "patient.h", while the actual implementation
 * resides separately in "patient.c".
 * ========================================================================== */

/**
 * create_patient:
 * Allocates dynamic memory on the heap for a new Patient record and initializes
 * all member fields with the provided values.
 *
 * @param token      The unique token number assigned to this patient.
 * @param name       Null-terminated string containing the patient's name.
 * @param age        Patient's age in years.
 * @param phone      Null-terminated string containing the contact number.
 * @param department Null-terminated string for the clinic/department.
 *
 * @return Patient*  Pointer to the newly created Patient struct on the heap,
 *                   or NULL if memory allocation fails.
 */
Patient* create_patient(int token, const char* name, int age, const char* phone, const char* department);

/**
 * free_patient:
 * Safely deallocates the heap memory previously reserved for a Patient struct,
 * preventing memory leaks.
 *
 * @param patient Pointer to the Patient struct to be deallocated.
 */
void free_patient(Patient* patient);

/**
 * get_status_string:
 * Maps an integer/enum PatientStatus value to a human-readable string literal.
 *
 * @param status The PatientStatus enumeration value.
 * @return const char* Pointer to a static string literal ("Waiting", "Called", "Completed").
 */
const char* get_status_string(PatientStatus status);

/**
 * patient_to_json:
 * Serializes a Patient struct into a standard JSON formatted string.
 * This function allows C data to be easily consumed by JavaScript / Web frontend.
 *
 * Example Output:
 * {"token":1,"name":"John","age":30,"phone":"1234567890","department":"General Medicine","status":0,"statusText":"Waiting"}
 *
 * @param patient     Pointer to the Patient struct to serialize (read-only).
 * @param buffer      Destination character array where JSON will be written.
 * @param buffer_size Maximum capacity of the destination buffer to prevent overflow.
 */
void patient_to_json(const Patient* patient, char* buffer, int buffer_size);

#endif /* PATIENT_H */
