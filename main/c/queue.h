/**
 * ============================================================================
 * FILE: queue.h
 * PROJECT: Hospital Management System (HMS) - WebAssembly Core
 * PURPOSE: Header file declaring the Queue data structures (Singly Linked List
 *          implementation of a First-In-First-Out FIFO Queue) and interface
 *          prototypes for hospital patient management.
 * ============================================================================
 *
 * ACADEMIC CONCEPTS COVERED:
 * 1. First-In-First-Out (FIFO) Abstract Data Type (ADT)
 *    - In a hospital clinic, fairness requires serving patients in the exact
 *      order of their arrival. A FIFO queue ensures that the first patient
 *      to arrive (Enqueue at rear) is the first patient to see the doctor
 *      (Dequeue from front).
 * 2. Self-Referential Data Structures (Linked List Nodes)
 *    - A struct that contains a pointer to another structure of the identical
 *      type: `struct QueueNode* next;`.
 *    - Allows chaining individual nodes dynamically in heap memory without
 *      requiring contiguous memory blocks.
 * 3. Linked List vs Array-based Queue
 *    - Array Queue: Enqueue/Dequeue operations often require O(N) element shifting
 *      or circular modulo indexing, with a fixed maximum capacity.
 *    - Linked List Queue: Enqueue at rear is O(1), Dequeue from front is O(1),
 *      and memory grows/shrinks dynamically on demand.
 * 4. Pointers to Pointers & Struct Mutation
 *    - Passing `PatientQueue* q` allows functions to directly mutate queue state
 *      (front/rear pointers, counters) by reference.
 * 5. Array of Pointers
 *    - `Patient* completed_patients[MAX_COMPLETED]` demonstrates managing a
 *      collection of heap references inside a fixed-size array.
 * ============================================================================
 */

#ifndef QUEUE_H
#define QUEUE_H

#include "patient.h" /* Patient structure and status definitions */

/* Maximum number of completed patient records retained in historical archive */
#define MAX_COMPLETED 100

/* ==========================================================================
 * 1. STRUCTURE: QueueNode (Linked List Element)
 * ==========================================================================
 * A node represents a single link in our linked list chain.
 * Notice the separation of concerns:
 * - 'patient' is a pointer to the actual domain data (Patient struct).
 * - 'next' is the structural link pointing to the successor node.
 *
 * This is a "self-referential structure" because inside the definition of
 * 'struct QueueNode', we declare a pointer 'struct QueueNode* next' that
 * points to another instance of the exact same struct type!
 * ========================================================================== */
typedef struct QueueNode {
    Patient* patient;        /* Pointer to the dynamic Patient record */
    struct QueueNode* next;  /* Self-referential pointer to the next node in line (or NULL) */
} QueueNode;

/* ==========================================================================
 * 2. STRUCTURE: PatientQueue (Queue Controller / Manager)
 * ==========================================================================
 * Encapsulates the entire state of the hospital's patient queue:
 *
 * - front              : Pointer to the very first node in line. Dequeue (calling
 *                        the next patient) happens here in O(1) time.
 * - rear               : Pointer to the last node in line. Enqueue (adding a new
 *                        patient) happens here in O(1) time.
 * - current_patient    : Pointer to the patient currently inside the doctor's
 *                        cabin (Status: STATUS_CALLED).
 * - completed_patients : Array of pointers holding up to MAX_COMPLETED patients
 *                        who have completed their consultations.
 * - completed_count    : Current count of archived completed patients.
 * - waiting_count      : Current number of patients waiting in the linked list.
 * - total_count        : Cumulative count of all patients registered today.
 * - next_token         : Monotonically increasing counter for issuing unique
 *                        tokens (1, 2, 3, ...).
 * ========================================================================== */
typedef struct {
    QueueNode* front;                           /* Front of the queue (next to be served) */
    QueueNode* rear;                            /* Rear of the queue (last added node) */
    Patient* current_patient;                   /* Currently being served (CALLED status) */
    Patient* completed_patients[MAX_COMPLETED];  /* Array of pointers to completed patients */
    int completed_count;                        /* Number of patients who finished consultation */
    int waiting_count;                          /* Number of patients currently in waiting queue */
    int total_count;                            /* Total patients registered in this session */
    int next_token;                             /* Auto-incrementing counter for unique token IDs */
} PatientQueue;

/* ==========================================================================
 * 3. QUEUE OPERATION PROTOTYPES
 * ========================================================================== */

/**
 * queue_init:
 * Initializes a PatientQueue instance to an empty, safe initial state.
 * Sets all pointers (front, rear, current_patient) to NULL, zeroes out all
 * counts, and initializes next_token to 1.
 *
 * @param q Pointer to the PatientQueue to initialize.
 */
void queue_init(PatientQueue* q);

/**
 * queue_add_patient (ENQUEUE):
 * Registers a new patient, assigns an auto-incremented token number,
 * wraps them in a newly allocated QueueNode, and appends the node to the
 * rear of the linked list queue.
 *
 * Time Complexity: O(1) - Constant time due to the rear pointer.
 *
 * @param q          Pointer to the PatientQueue.
 * @param name       Patient's name string.
 * @param age        Patient's age.
 * @param phone      Patient's phone number string.
 * @param department Hospital department string.
 *
 * @return int The assigned token number (>= 1), or -1 if memory allocation failed.
 */
int queue_add_patient(PatientQueue* q, const char* name, int age, const char* phone, const char* department);

/**
 * queue_call_next (DEQUEUE):
 * Removes the patient at the front of the queue and promotes them to
 * current_patient (STATUS_CALLED). The front QueueNode container is freed,
 * but the underlying Patient struct is preserved!
 *
 * Time Complexity: O(1) - Constant time due to the front pointer.
 *
 * @param q Pointer to the PatientQueue.
 *
 * @return int Token number of the called patient.
 *             Returns -1 if the queue is empty.
 *             Returns -2 if a patient is ALREADY being served (doctor busy).
 */
int queue_call_next(PatientQueue* q);

/**
 * queue_complete_current:
 * Concludes the consultation for the current_patient. Updates their status
 * to STATUS_COMPLETED, appends their pointer to the completed_patients array,
 * and clears current_patient back to NULL.
 *
 * @param q Pointer to the PatientQueue.
 *
 * @return int Token number of the completed patient, or -1 if no patient was active.
 */
int queue_complete_current(PatientQueue* q);

/**
 * queue_get_position:
 * Performs linear traversal to find the 1-based line position of a token.
 *
 * @param q     Pointer to the PatientQueue.
 * @param token Token number to search for.
 *
 * @return int
 *          0  : Patient is currently being served (current_patient).
 *         >0  : 1-based position in waiting queue (1 = next in line).
 *         -2  : Patient has already completed their consultation.
 *         -1  : Token not found anywhere in the system.
 */
int queue_get_position(PatientQueue* q, int token);

/**
 * queue_get_waiting_count:
 * Returns the number of patients currently waiting in the linked list queue.
 *
 * @param q Pointer to the PatientQueue.
 * @return int Number of waiting patients.
 */
int queue_get_waiting_count(PatientQueue* q);

/**
 * queue_get_completed_count:
 * Returns the count of patients who have completed consultation.
 *
 * @param q Pointer to the PatientQueue.
 * @return int Number of completed patients.
 */
int queue_get_completed_count(PatientQueue* q);

/**
 * queue_get_total_count:
 * Returns the total number of patients registered in this session.
 *
 * @param q Pointer to the PatientQueue.
 * @return int Total patients count.
 */
int queue_get_total_count(PatientQueue* q);

/**
 * queue_get_next_patient_json:
 * Returns a JSON representation of the patient currently at the front of the
 * waiting queue (the next in line to see the doctor).
 *
 * @param q Pointer to the PatientQueue.
 * @return const char* Pointer to static JSON string, or "{}" if queue is empty.
 */
const char* queue_get_next_patient_json(PatientQueue* q);

/**
 * queue_get_all_patients_json:
 * Serializes the entire state of the hospital into a single JSON array:
 * [current_patient, ...waiting_patients (front to rear), ...completed_patients].
 *
 * @param q Pointer to the PatientQueue.
 * @return const char* Pointer to static JSON array string.
 */
const char* queue_get_all_patients_json(PatientQueue* q);

/**
 * queue_get_patient_info_json:
 * Searches for a patient by token number across current, waiting, and
 * completed records, and serializes their data to JSON.
 *
 * @param q     Pointer to the PatientQueue.
 * @param token Token number to query.
 * @return const char* Pointer to JSON object string, or "{}" if not found.
 */
const char* queue_get_patient_info_json(PatientQueue* q, int token);

/**
 * queue_reset:
 * Clears the entire queue, systematically traversing and freeing all
 * QueueNodes and Patient structs on the heap to prevent memory leaks,
 * then re-initializes the queue to empty state.
 *
 * @param q Pointer to the PatientQueue.
 */
void queue_reset(PatientQueue* q);

/**
 * queue_restore_patient:
 * Restores a patient with an explicitly provided token and status.
 * Used when restoring session state from web storage (e.g., localStorage).
 * Automatically updates next_token to prevent future ID collisions.
 *
 * @param q          Pointer to the PatientQueue.
 * @param name       Patient name.
 * @param age        Patient age.
 * @param phone      Patient phone.
 * @param department Hospital department.
 * @param status     Integer representation of PatientStatus (0, 1, 2).
 * @param token      Explicit token number to assign.
 *
 * @return int The restored token number, or -1 on allocation failure.
 */
int queue_restore_patient(PatientQueue* q, const char* name, int age, const char* phone, const char* department, int status, int token);

#endif /* QUEUE_H */
