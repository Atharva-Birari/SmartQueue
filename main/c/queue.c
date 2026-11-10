/**
 * ============================================================================
 * FILE: queue.c
 * PROJECT: Hospital Management System (HMS) - WebAssembly Core
 * PURPOSE: Full implementation of the FIFO Patient Queue using a Singly
 *          Linked List, dynamic memory allocation, and JSON serialization.
 * ============================================================================
 *
 * ACADEMIC CONCEPTS MASTERCLASS:
 * 1. FIFO (First-In, First-Out) Principle:
 *    - In a FIFO queue, insertions occur exclusively at the REAR (Enqueue),
 *      and deletions occur exclusively at the FRONT (Dequeue).
 *    - Analogy: A ticket counter line where the person who arrives first
 *      is served first.
 *
 * 2. Singly Linked List Implementation:
 *    - Nodes are independent blocks of memory allocated dynamically on the heap.
 *    - Each node contains domain data (Patient*) and a reference to the next node.
 *    - Why maintain BOTH 'front' and 'rear' pointers?
 *      * With only 'front', Enqueue would require traversing all N nodes: O(N) time.
 *      * With 'rear', Enqueue directly updates rear->next: O(1) constant time!
 *      * Dequeue from 'front' is also O(1) constant time.
 *
 * 3. Separation of Node Container vs Data Payload:
 *    - The QueueNode is merely a structural container ("envelope").
 *    - The Patient struct is the payload ("letter").
 *    - When calling the next patient (Dequeue), we deallocate the QueueNode
 *      wrapper with free(), but we KEEP the Patient struct alive as it moves
 *      to the 'current_patient' active service state!
 *
 * 4. Preventing Memory Leaks (Clean Teardown):
 *    - When resetting or clearing a linked list, every node must be visited
 *      and freed sequentially. Storing `curr->next` before calling `free(curr)`
 *      is vital; otherwise, accessing `curr->next` after `free(curr)` causes
 *      an illegal "use-after-free" bug!
 * ============================================================================
 */

#include <stdio.h>   /* Standard I/O operations */
#include <stdlib.h>  /* Dynamic memory (malloc, free) */
#include <string.h>  /* String manipulation (strlen, memcpy, snprintf) */
#include "queue.h"   /* Queue structures and function prototypes */

/* ==========================================================================
 * STATIC JSON BUFFER:
 * A dedicated 16KB static buffer used to construct and return serialized
 * JSON strings to WebAssembly callers.
 *
 * Why static?
 * - In WebAssembly, returning a local stack buffer is invalid because stack
 *   memory is wiped upon return.
 * - Allocating with malloc() on every JSON call would require the JavaScript
 *   host to call a C free() function to prevent leaks.
 * - A persistent static buffer in the WASM linear memory data segment allows
 *   C to format the string, return its memory address (pointer), and allow
 *   JavaScript UTF8ToString(ptr) to read it immediately without allocation fuss.
 * ========================================================================== */
static char json_buffer[16384];

/**
 * ============================================================================
 * FUNCTION: queue_init
 * ============================================================================
 * CONCEPT: Data Structure Initialization & Avoiding Wild Pointers
 *
 * In C, uninitialized pointers contain arbitrary garbage addresses ("wild pointers").
 * Dereferencing an uninitialized pointer leads to unpredictable crashes.
 *
 * queue_init ensures all pointers begin safely at NULL, all counts are 0,
 * and the token generator starts at 1.
 * ============================================================================
 */
void queue_init(PatientQueue* q) {
    if (q == NULL) {
        return;
    }

    /* Initialize queue boundary pointers to NULL (represents an empty queue) */
    q->front = NULL;
    q->rear = NULL;

    /* No patient is currently being attended */
    q->current_patient = NULL;

    /* Initialize all completed patient array slots to NULL */
    for (int i = 0; i < MAX_COMPLETED; i++) {
        q->completed_patients[i] = NULL;
    }

    /* Initialize counters */
    q->completed_count = 0;
    q->waiting_count = 0;
    q->total_count = 0;

    /* Token IDs begin at 1 for the first arriving patient */
    q->next_token = 1;
}

/**
 * ============================================================================
 * FUNCTION: queue_add_patient (ENQUEUE)
 * ============================================================================
 * CONCEPT: Linked List Insertion at the Tail (O(1) Enqueue)
 *
 * Steps in Linked List Enqueue:
 * 1. Allocate a new QueueNode on the heap using malloc().
 * 2. Create the new Patient record with create_patient().
 * 3. Link node->patient to the patient, and set node->next to NULL
 *    (since this new node is now the very last element in line).
 * 4. Update the Queue pointers:
 *    - CASE A: Queue was EMPTY (rear == NULL):
 *      Both 'front' and 'rear' must point to this solitary new node.
 *    - CASE B: Queue was NOT EMPTY:
 *      The old rear's 'next' pointer connects to the new node: `rear->next = node;`
 *      Then, 'rear' is advanced to point to the new node: `rear = node;`
 * 5. Increment statistics (next_token, waiting_count, total_count).
 * 6. Return the assigned token number.
 * ============================================================================
 */
int queue_add_patient(PatientQueue* q, const char* name, int age, const char* phone, const char* department) {
    if (q == NULL) {
        return -1;
    }

    /* Step 1: Allocate memory on the heap for the new linked list node */
    QueueNode* new_node = (QueueNode*)malloc(sizeof(QueueNode));
    if (new_node == NULL) {
        return -1; /* Heap allocation failed (Out of memory) */
    }

    /* Step 2: Allocate and initialize the Patient data payload */
    int assigned_token = q->next_token;
    Patient* new_patient = create_patient(assigned_token, name, age, phone, department);
    if (new_patient == NULL) {
        /* If patient creation failed, free the node we just allocated to avoid leak! */
        free(new_node);
        return -1;
    }

    /* Step 3: Populate the new node's fields */
    new_node->patient = new_patient;
    new_node->next = NULL; /* As the last element, it has no successor */

    /* Step 4: Insert the node into the linked list queue */
    if (q->rear == NULL) {
        /* CASE A: The queue is currently empty.
         * The new node is simultaneously both the front and the rear of the line. */
        q->front = new_node;
        q->rear = new_node;
    } else {
        /* CASE B: The queue already has one or more waiting patients.
         * Link the current rear's 'next' pointer to our new node. */
        q->rear->next = new_node;
        /* Advance the rear pointer so it points to our newly added tail node. */
        q->rear = new_node;
    }

    /* Step 5: Update queue counters and auto-increment token ID */
    q->next_token++;
    q->waiting_count++;
    q->total_count++;

    /* Return the unique token number assigned to this patient */
    return assigned_token;
}

/**
 * ============================================================================
 * FUNCTION: queue_call_next (DEQUEUE)
 * ============================================================================
 * CONCEPT: Linked List Removal from Head (O(1) Dequeue)
 *
 * In FIFO order, the patient who has waited the longest is at 'front'.
 * When the doctor calls the next patient:
 *
 * Validation:
 * - If queue is empty (front == NULL), there is no one to call -> return -1.
 * - If a patient is ALREADY in consultation (current_patient != NULL),
 *   the doctor must complete that visit before calling another -> return -2.
 *
 * Dequeue Steps:
 * 1. Temporarily save the front node pointer: `temp = q->front;`
 * 2. Extract the patient pointer: `patient = temp->patient;`
 * 3. Advance the front pointer to the next node: `q->front = q->front->next;`
 * 4. If front becomes NULL (queue is now empty), also set rear = NULL.
 * 5. Update the patient's status to STATUS_CALLED.
 * 6. Assign q->current_patient = patient.
 * 7. Decrement waiting_count.
 * 8. Crucial Memory Step: Free the QueueNode container `free(temp)`, but
 *    KEEP the patient data alive!
 * 9. Return the called patient's token number.
 * ============================================================================
 */
int queue_call_next(PatientQueue* q) {
    if (q == NULL) {
        return -1;
    }

    /* Condition: Queue is empty */
    if (q->front == NULL) {
        return -1;
    }

    /* Condition: A patient is already currently being served */
    if (q->current_patient != NULL) {
        return -2;
    }

    /* Step 1 & 2: Grab the front node and its patient payload */
    QueueNode* node_to_remove = q->front;
    Patient* called_patient = node_to_remove->patient;

    /* Step 3: Advance front pointer to the next waiting node */
    q->front = q->front->next;

    /* Step 4: If queue is now empty, rear must also be reset to NULL */
    if (q->front == NULL) {
        q->rear = NULL;
    }

    /* Step 5: Update patient status to CALLED (in consultation) */
    called_patient->status = STATUS_CALLED;

    /* Step 6: Mark as active consultation */
    q->current_patient = called_patient;

    /* Step 7: Decrement waiting count */
    q->waiting_count--;

    /* Step 8: Save token number, then deallocate the node wrapper.
     * NOTICE: We do NOT call free_patient(called_patient) here because
     * the patient is now active in current_patient! */
    int token = called_patient->token_number;
    free(node_to_remove);

    return token;
}

/**
 * ============================================================================
 * FUNCTION: queue_complete_current
 * ============================================================================
 * CONCEPT: State Transition & Array-based Archival
 *
 * When the doctor finishes consultation with current_patient:
 * 1. Check if current_patient exists (return -1 if NULL).
 * 2. Update status to STATUS_COMPLETED.
 * 3. Add the patient pointer to the completed_patients[] array (bounded by MAX_COMPLETED).
 * 4. Increment completed_count.
 * 5. Clear q->current_patient to NULL so doctor is ready for the next patient.
 * 6. Return the completed patient's token.
 * ============================================================================
 */
int queue_complete_current(PatientQueue* q) {
    if (q == NULL || q->current_patient == NULL) {
        return -1; /* No active consultation in progress */
    }

    Patient* patient = q->current_patient;
    int token = patient->token_number;

    /* Update status to completed */
    patient->status = STATUS_COMPLETED;

    /* Archive into completed array if capacity permits */
    if (q->completed_count < MAX_COMPLETED) {
        q->completed_patients[q->completed_count] = patient;
        q->completed_count++;
    } else {
        /* If completed history array is full, free this record to prevent leak */
        free_patient(patient);
    }

    /* Clear active patient slot */
    q->current_patient = NULL;

    return token;
}

/**
 * ============================================================================
 * FUNCTION: queue_get_position
 * ============================================================================
 * CONCEPT: Linear Traversal of a Linked List & Array Searching
 *
 * Searches for a given token number across the hospital states:
 * 1. Check if it matches the current_patient (returns 0: being served).
 * 2. Traverse the waiting queue linked list node by node (1-based position).
 * 3. Search the completed_patients array (returns -2: completed).
 * 4. Return -1 if not found anywhere.
 *
 * Linked List Traversal Pattern:
 *   QueueNode* curr = q->front;
 *   while (curr != NULL) {
 *       // process curr->patient
 *       curr = curr->next; // step forward
 *   }
 * ============================================================================
 */
int queue_get_position(PatientQueue* q, int token) {
    if (q == NULL) {
        return -1;
    }

    /* Check 1: Is this patient currently with the doctor? */
    if (q->current_patient != NULL && q->current_patient->token_number == token) {
        return 0; /* 0 indicates "currently being served" */
    }

    /* Check 2: Traverse the linked list of waiting patients */
    QueueNode* current_node = q->front;
    int position = 1; /* 1-based index: position 1 means "next up" */

    while (current_node != NULL) {
        if (current_node->patient != NULL && current_node->patient->token_number == token) {
            return position; /* Found in waiting line */
        }
        current_node = current_node->next; /* Move to subsequent node */
        position++;
    }

    /* Check 3: Has this patient already completed their appointment? */
    for (int i = 0; i < q->completed_count; i++) {
        if (q->completed_patients[i] != NULL && q->completed_patients[i]->token_number == token) {
            return -2; /* -2 indicates "already completed" */
        }
    }

    /* Not found in any category */
    return -1;
}

/**
 * ============================================================================
 * COUNTER GETTERS:
 * Safe, read-only accessor functions following encapsulation principles.
 * ============================================================================
 */
int queue_get_waiting_count(PatientQueue* q) {
    return (q != NULL) ? q->waiting_count : 0;
}

int queue_get_completed_count(PatientQueue* q) {
    return (q != NULL) ? q->completed_count : 0;
}

int queue_get_total_count(PatientQueue* q) {
    return (q != NULL) ? q->total_count : 0;
}

/**
 * ============================================================================
 * FUNCTION: queue_get_next_patient_json
 * ============================================================================
 * Serializes the patient currently at the front of the queue to JSON.
 * Returns "{}" if no patients are waiting.
 * ============================================================================
 */
const char* queue_get_next_patient_json(PatientQueue* q) {
    if (q == NULL || q->front == NULL || q->front->patient == NULL) {
        return "{}";
    }

    /* Serialize front patient into static json_buffer */
    patient_to_json(q->front->patient, json_buffer, sizeof(json_buffer));
    return json_buffer;
}

/**
 * ============================================================================
 * FUNCTION: queue_get_all_patients_json
 * ============================================================================
 * CONCEPT: Iterative JSON Array Assembly with Buffer Protection
 *
 * Traverses all patient records in the system and concatenates them into
 * a single JSON array format:
 * [
 *   {"token":1, "name":"Alice", ...},
 *   {"token":2, "name":"Bob", ...}
 * ]
 *
 * Sequence of addition:
 * 1. current_patient (if currently in session)
 * 2. All waiting patients from front to rear in linked list order
 * 3. All completed patients stored in the history array
 * ============================================================================
 */
const char* queue_get_all_patients_json(PatientQueue* q) {
    if (q == NULL) {
        return "[]";
    }

    /* Start JSON array */
    int offset = 0;
    json_buffer[offset++] = '[';
    json_buffer[offset] = '\0';

    int is_first = 1;
    char temp_buffer[512];

    /* Sub-routine to append a patient safely */
    #define APPEND_PATIENT(p) do { \
        if ((p) != NULL) { \
            patient_to_json((p), temp_buffer, sizeof(temp_buffer)); \
            int len = (int)strlen(temp_buffer); \
            if (!is_first) { \
                if (offset + 1 < (int)sizeof(json_buffer) - 2) { \
                    json_buffer[offset++] = ','; \
                    json_buffer[offset] = '\0'; \
                } \
            } \
            if (offset + len < (int)sizeof(json_buffer) - 2) { \
                memcpy(json_buffer + offset, temp_buffer, len); \
                offset += len; \
                json_buffer[offset] = '\0'; \
                is_first = 0; \
            } \
        } \
    } while(0)

    /* 1. Add current patient if exists */
    if (q->current_patient != NULL) {
        APPEND_PATIENT(q->current_patient);
    }

    /* 2. Traverse waiting queue linked list */
    QueueNode* curr = q->front;
    while (curr != NULL) {
        APPEND_PATIENT(curr->patient);
        curr = curr->next;
    }

    /* 3. Add completed patients from array */
    for (int i = 0; i < q->completed_count; i++) {
        APPEND_PATIENT(q->completed_patients[i]);
    }

    #undef APPEND_PATIENT

    /* Close JSON array */
    if (offset < (int)sizeof(json_buffer) - 2) {
        json_buffer[offset++] = ']';
        json_buffer[offset] = '\0';
    }

    return json_buffer;
}

/**
 * ============================================================================
 * FUNCTION: queue_get_patient_info_json
 * ============================================================================
 * Searches for a specific token number across active, waiting, and completed
 * records and serializes that patient's info to JSON.
 * Returns "{}" if not found.
 * ============================================================================
 */
const char* queue_get_patient_info_json(PatientQueue* q, int token) {
    if (q == NULL) {
        return "{}";
    }

    /* 1. Check current patient */
    if (q->current_patient != NULL && q->current_patient->token_number == token) {
        patient_to_json(q->current_patient, json_buffer, sizeof(json_buffer));
        return json_buffer;
    }

    /* 2. Search waiting queue linked list */
    QueueNode* curr = q->front;
    while (curr != NULL) {
        if (curr->patient != NULL && curr->patient->token_number == token) {
            patient_to_json(curr->patient, json_buffer, sizeof(json_buffer));
            return json_buffer;
        }
        curr = curr->next;
    }

    /* 3. Search completed patients array */
    for (int i = 0; i < q->completed_count; i++) {
        if (q->completed_patients[i] != NULL && q->completed_patients[i]->token_number == token) {
            patient_to_json(q->completed_patients[i], json_buffer, sizeof(json_buffer));
            return json_buffer;
        }
    }

    /* Not found */
    return "{}";
}

/**
 * ============================================================================
 * FUNCTION: queue_reset
 * ============================================================================
 * CONCEPT: Systematic Dynamic Memory Cleanup & Preventing Leaks
 *
 * When resetting the queue, we must free EVERY heap allocation we ever made:
 * 1. For every waiting node:
 *    - Save `next = curr->next;`
 *    - Call `free_patient(curr->patient);` to free the Patient struct.
 *    - Call `free(curr);` to free the QueueNode container.
 *    - Repeat until the entire list is traversed.
 * 2. Free `current_patient` if active.
 * 3. Free each patient in `completed_patients[]`.
 * 4. Call `queue_init(q)` to reset all fields cleanly.
 * ============================================================================
 */
void queue_reset(PatientQueue* q) {
    if (q == NULL) {
        return;
    }

    /* Step 1: Free all nodes and patients in the waiting linked list */
    QueueNode* curr = q->front;
    while (curr != NULL) {
        QueueNode* next_node = curr->next; /* Save next pointer before freeing curr! */

        if (curr->patient != NULL) {
            free_patient(curr->patient); /* Free patient data */
        }
        free(curr); /* Free linked list node container */

        curr = next_node; /* Advance */
    }

    /* Step 2: Free currently active patient if any */
    if (q->current_patient != NULL) {
        free_patient(q->current_patient);
        q->current_patient = NULL;
    }

    /* Step 3: Free all completed patient records */
    for (int i = 0; i < q->completed_count; i++) {
        if (q->completed_patients[i] != NULL) {
            free_patient(q->completed_patients[i]);
            q->completed_patients[i] = NULL;
        }
    }

    /* Step 4: Re-initialize the queue struct to fresh empty state */
    queue_init(q);
}

/**
 * ============================================================================
 * FUNCTION: queue_restore_patient
 * ============================================================================
 * CONCEPT: State Hydration / Deserialization
 *
 * Restores a patient with a specific, predetermined token number and status.
 * This is used when rebuilding queue state from persistent web storage
 * (e.g., localStorage).
 *
 * Logic:
 * 1. Create Patient using create_patient() with the explicit token.
 * 2. Assign patient->status = status.
 * 3. Route patient according to status:
 *    - STATUS_WAITING: Enqueue at rear (allocate QueueNode).
 *    - STATUS_CALLED: Set as current_patient.
 *    - STATUS_COMPLETED: Store in completed_patients array.
 * 4. Keep next_token ahead: `next_token = max(next_token, token + 1)`.
 * 5. Update appropriate counters.
 * ============================================================================
 */
int queue_restore_patient(PatientQueue* q, const char* name, int age, const char* phone, const char* department, int status, int token) {
    if (q == NULL) {
        return -1;
    }

    /* Step 1: Allocate patient with the specified token */
    Patient* patient = create_patient(token, name, age, phone, department);
    if (patient == NULL) {
        return -1;
    }

    /* Step 2: Set status directly */
    patient->status = (PatientStatus)status;

    /* Step 3: Route into correct queue subsystem */
    if (patient->status == STATUS_WAITING) {
        QueueNode* new_node = (QueueNode*)malloc(sizeof(QueueNode));
        if (new_node == NULL) {
            free_patient(patient);
            return -1;
        }
        new_node->patient = patient;
        new_node->next = NULL;

        if (q->rear == NULL) {
            q->front = new_node;
            q->rear = new_node;
        } else {
            q->rear->next = new_node;
            q->rear = new_node;
        }
        q->waiting_count++;
    } else if (patient->status == STATUS_CALLED) {
        /* Set as currently being attended */
        q->current_patient = patient;
    } else if (patient->status == STATUS_COMPLETED) {
        if (q->completed_count < MAX_COMPLETED) {
            q->completed_patients[q->completed_count] = patient;
            q->completed_count++;
        } else {
            free_patient(patient);
            return -1;
        }
    }

    /* Step 4: Increment total registered count */
    q->total_count++;

    /* Step 5: Ensure auto-increment next_token stays higher than any restored token */
    if (token >= q->next_token) {
        q->next_token = token + 1;
    }

    return token;
}
