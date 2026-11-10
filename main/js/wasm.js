/**
 * ============================================================================
 * FILE: wasm.js
 * PROJECT: Hospital Management System (HMS) - Smart Queue Management
 * PURPOSE: WebAssembly JavaScript Bridge Module.
 *          Wraps Emscripten-compiled C functions via Module.cwrap for clean,
 *          type-safe, and high-performance frontend queue operations.
 * ============================================================================
 * 
 * ACADEMIC CONCEPTS COVERED:
 * 1. WebAssembly (WASM) JavaScript Interop:
 *    - Emscripten provides a virtual memory heap (Module.HEAP8, HEAP32, etc.)
 *      and conversion helpers (ccall / cwrap).
 * 2. cwrap vs ccall:
 *    - `cwrap` creates a reusable, optimized JavaScript wrapper function around
 *      an exported C function symbol, caching type conversions.
 *    - `ccall` executes an exported C function once with ad-hoc arguments.
 *    - We use `cwrap` for maximum runtime performance.
 * 3. Data Marshaling:
 *    - Numbers (int, float) pass natively between JS and C registers.
 *    - Strings: JavaScript UTF-16 strings are automatically encoded into
 *      null-terminated UTF-8 byte arrays in C memory. Returning strings from C
 *      resolves their memory pointers into JavaScript strings via UTF8ToString.
 * 4. JSON Serialization over WASM Boundary:
 *    - Rather than manually constructing complex structs across memory offsets,
 *      C serializes records into standard JSON strings. JavaScript parses them
 *      using native `JSON.parse()`.
 * ============================================================================
 */

const HospitalWASM = (() => {
    // Module readiness state flag
    let _ready = false;
    
    // Reference to the active Emscripten Module
    let _module = null;
    
    // Cached C function wrappers created via cwrap
    let _addPatient = null;
    let _getNextPatientJson = null;
    let _callNextPatient = null;
    let _completeCurrentPatient = null;
    let _getQueuePosition = null;
    let _getWaitingCount = null;
    let _getCompletedCount = null;
    let _getTotalCount = null;
    let _getAllPatientsJson = null;
    let _getPatientInfo = null;
    let _resetQueue = null;
    let _restorePatient = null;

    /**
     * Initializes the WebAssembly bridge by binding to the global Emscripten Module.
     * Maps all exported C symbols to callable JavaScript functions.
     * 
     * @param {Object} [customModule] Optional explicit Emscripten Module instance.
     * @returns {boolean} True if initialization succeeded, false otherwise.
     */
    function init(customModule) {
        try {
            // Resolve Emscripten Module from parameter or global scope
            if (customModule) {
                _module = customModule;
            } else if (typeof Module !== 'undefined' && Module) {
                _module = Module;
            } else if (typeof window !== 'undefined' && window.Module) {
                _module = window.Module;
            } else {
                console.error('[HospitalWASM] Global Emscripten Module not found.');
                return false;
            }

            // Verify that cwrap is available on the Module
            if (typeof _module.cwrap !== 'function') {
                console.error('[HospitalWASM] Module.cwrap is not a function. Check Emscripten build flags.');
                return false;
            }

            /*
             * Module.cwrap signature:
             * cwrap(cFunctionName, returnType, [argumentTypes])
             * 
             * Types supported by Emscripten:
             * - 'number' : maps to C int, float, double, or pointer
             * - 'string' : maps to C const char* (automatically converts UTF-8 <-> UTF-16)
             * - null     : maps to C void return
             * - 'array'  : maps to C array/buffer
             */

            // 1. add_patient: int add_patient(const char*, int, const char*, const char*)
            _addPatient = _module.cwrap('add_patient', 'number', ['string', 'number', 'string', 'string']);

            // 2. get_next_patient_json: const char* get_next_patient_json(void)
            _getNextPatientJson = _module.cwrap('get_next_patient_json', 'string', []);

            // 3. call_next_patient: int call_next_patient(void)
            _callNextPatient = _module.cwrap('call_next_patient', 'number', []);

            // 4. complete_current_patient: int complete_current_patient(void)
            _completeCurrentPatient = _module.cwrap('complete_current_patient', 'number', []);

            // 5. get_queue_position: int get_queue_position(int token)
            _getQueuePosition = _module.cwrap('get_queue_position', 'number', ['number']);

            // 6. get_waiting_count: int get_waiting_count(void)
            _getWaitingCount = _module.cwrap('get_waiting_count', 'number', []);

            // 7. get_completed_count: int get_completed_count(void)
            _getCompletedCount = _module.cwrap('get_completed_count', 'number', []);

            // 8. get_total_count: int get_total_count(void)
            _getTotalCount = _module.cwrap('get_total_count', 'number', []);

            // 9. get_all_patients_json: const char* get_all_patients_json(void)
            _getAllPatientsJson = _module.cwrap('get_all_patients_json', 'string', []);

            // 10. get_patient_info: const char* get_patient_info(int token)
            _getPatientInfo = _module.cwrap('get_patient_info', 'string', ['number']);

            // 11. reset_queue: void reset_queue(void)
            _resetQueue = _module.cwrap('reset_queue', null, []);

            // 12. restore_patient: int restore_patient(const char*, int, const char*, const char*, int, int)
            _restorePatient = _module.cwrap('restore_patient', 'number', ['string', 'number', 'string', 'string', 'number', 'number']);

            _ready = true;
            console.log('%c[HospitalWASM] WebAssembly C Queue Bridge successfully initialized.', 'color: #059669; font-weight: bold;');
            return true;
        } catch (error) {
            console.error('[HospitalWASM] Failed to initialize WebAssembly bridge:', error);
            _ready = false;
            return false;
        }
    }

    /**
     * Helper to verify bridge readiness prior to C calls.
     * @private
     */
    function _assertReady() {
        if (!_ready) {
            throw new Error('[HospitalWASM] WASM module is not initialized yet. Call HospitalWASM.init() first.');
        }
    }

    // Public API exposing safe, wrapped operations
    return {
        /**
         * Initialize the WASM wrapper bindings.
         */
        init,

        /**
         * Returns true if the WASM C module has been loaded and initialized.
         * @returns {boolean}
         */
        isReady: () => _ready,

        /**
         * Enqueues a new patient record into the C linked-list queue.
         * 
         * @param {string} name Patient's full name
         * @param {number} age Patient's age in years
         * @param {string} phone Contact telephone number
         * @param {string} dept Clinical department
         * @returns {number} The newly generated sequential token number (> 0), or -1 on failure
         */
        addPatient: (name, age, phone, dept) => {
            _assertReady();
            const safeName = String(name || '').trim();
            const safeAge = parseInt(age, 10) || 0;
            const safePhone = String(phone || '').trim();
            const safeDept = String(dept || '').trim();
            return _addPatient(safeName, safeAge, safePhone, safeDept);
        },

        /**
         * Retrieves the patient at the head of the waiting queue as a parsed object.
         * 
         * @returns {Object|null} Patient object or null if waiting queue is empty
         */
        getNextPatientJson: () => {
            _assertReady();
            try {
                const raw = _getNextPatientJson();
                if (!raw || raw === '{}') return null;
                const parsed = JSON.parse(raw);
                return Object.keys(parsed).length > 0 ? parsed : null;
            } catch (err) {
                console.warn('[HospitalWASM] Error parsing next patient JSON:', err);
                return null;
            }
        },

        /**
         * Dequeues the next waiting patient and moves them into the active consultation cabin.
         * 
         * @returns {number} Token number of called patient,
         *                   -1 if queue is empty,
         *                   -2 if another patient is already currently being served
         */
        callNextPatient: () => {
            _assertReady();
            return _callNextPatient();
        },

        /**
         * Marks the currently attended patient as Completed and archives the record.
         * 
         * @returns {number} Token number of completed patient, or -1 if no active patient
         */
        completeCurrentPatient: () => {
            _assertReady();
            return _completeCurrentPatient();
        },

        /**
         * Calculates the line position for a given token number.
         * 
         * @param {number} token Token number to locate
         * @returns {number}
         *           0 : Currently being served in doctor's cabin
         *          >0 : 1-based position in waiting line (1 = next in line)
         *          -1 : Token not found in active or waiting records
         *          -2 : Token already marked as Completed
         */
        getQueuePosition: (token) => {
            _assertReady();
            return _getQueuePosition(parseInt(token, 10));
        },

        /**
         * Gets the total number of patients currently waiting in line.
         * @returns {number}
         */
        getWaitingCount: () => {
            _assertReady();
            return _getWaitingCount();
        },

        /**
         * Gets the total number of consultations completed today.
         * @returns {number}
         */
        getCompletedCount: () => {
            _assertReady();
            return _getCompletedCount();
        },

        /**
         * Gets the grand total of all patients registered today (waiting + serving + completed).
         * @returns {number}
         */
        getTotalCount: () => {
            _assertReady();
            return _getTotalCount();
        },

        /**
         * Returns an array of all patient records currently tracked in C memory.
         * Ordered logically: serving first, then waiting queue, then completed list.
         * 
         * @returns {Array<Object>} List of patient objects
         */
        getAllPatients: () => {
            _assertReady();
            try {
                const raw = _getAllPatientsJson();
                if (!raw || raw === '[]' || raw === '{}') return [];
                const parsed = JSON.parse(raw);
                return Array.isArray(parsed) ? parsed : [];
            } catch (err) {
                console.warn('[HospitalWASM] Error parsing all patients JSON:', err);
                return [];
            }
        },

        /**
         * Retrieves full patient details for a specific token number.
         * 
         * @param {number} token Token number
         * @returns {Object|null} Patient object or null if not found
         */
        getPatientInfo: (token) => {
            _assertReady();
            try {
                const raw = _getPatientInfo(parseInt(token, 10));
                if (!raw || raw === '{}') return null;
                const parsed = JSON.parse(raw);
                return Object.keys(parsed).length > 0 ? parsed : null;
            } catch (err) {
                console.warn(`[HospitalWASM] Error parsing patient info for token #${token}:`, err);
                return null;
            }
        },

        /**
         * Wipes all dynamic nodes from C heap memory and resets token counter to 1.
         */
        resetQueue: () => {
            _assertReady();
            _resetQueue();
        },

        /**
         * Restores an individual patient record into the C queue structure with its
         * original token number and status. Used for hydrating state from LocalStorage.
         * 
         * @param {string} name Patient name
         * @param {number} age Patient age
         * @param {string} phone Contact phone number
         * @param {string} dept Hospital department
         * @param {number} status Status code: 0 = Waiting, 1 = Called, 2 = Completed
         * @param {number} token Preserved token ID
         * @returns {number} Restored token number, or -1 on error
         */
        restorePatient: (name, age, phone, dept, status, token) => {
            _assertReady();
            const safeName = String(name || '').trim();
            const safeAge = parseInt(age, 10) || 0;
            const safePhone = String(phone || '').trim();
            const safeDept = String(dept || '').trim();
            const safeStatus = parseInt(status, 10) || 0;
            const safeToken = parseInt(token, 10) || 0;

            return _restorePatient(safeName, safeAge, safePhone, safeDept, safeStatus, safeToken);
        }
    };
})();

// Attach to window object for universal browser accessibility
if (typeof window !== 'undefined') {
    window.HospitalWASM = HospitalWASM;
}
