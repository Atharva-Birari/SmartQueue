/**
 * ============================================================================
 * FILE: storage.js
 * PROJECT: Hospital Management System (HMS) - Smart Queue Management
 * PURPOSE: LocalStorage Persistence Layer.
 *          Persists active queue state, consultation progress, and assigned
 *          token records across browser reloads. On startup, this stored data
 *          is fed back into the C WebAssembly engine to restore exact state.
 * ============================================================================
 * 
 * ACADEMIC CONCEPTS COVERED:
 * 1. Client-Side Web Storage API:
 *    - `localStorage` provides persistent key-value storage in UTF-16 string format.
 *    - Data survives page reloads, browser restarts, and tab closures.
 * 2. State Hydration / Serialization:
 *    - Complex C data structures cannot be directly serialized to disk by WASM.
 *    - We bridge this by serializing C state to JSON, storing in LocalStorage,
 *      and replaying the state back into C's linked list upon page initialization.
 * 3. Fault Tolerance & Storage Quota Handling:
 *    - Uses try-catch blocks to catch `QuotaExceededError` or private browsing
 *      restrictions, logging helpful warnings without crashing the UI.
 * ============================================================================
 */

const Storage = (() => {
    // Unique keys for LocalStorage to avoid key collisions
    const STORAGE_KEY = 'medqueue_patients';
    const LAST_TOKEN_KEY = 'medqueue_last_token';

    /**
     * Checks if LocalStorage is available and writable in the current browser.
     * @private
     * @returns {boolean}
     */
    function _isAvailable() {
        try {
            const testKey = '__medqueue_test__';
            localStorage.setItem(testKey, testKey);
            localStorage.removeItem(testKey);
            return true;
        } catch (e) {
            console.warn('[Storage] LocalStorage is not available or disabled:', e);
            return false;
        }
    }

    return {
        /**
         * Saves the entire list of patients currently in the hospital system.
         * Typically called immediately after any queue state mutation (add, call, complete, reset).
         * 
         * @param {Array<Object>} patients Array of patient objects from HospitalWASM.getAllPatients()
         * @returns {boolean} True if successfully saved, false otherwise
         */
        savePatients(patients) {
            if (!_isAvailable()) return false;
            try {
                if (!Array.isArray(patients)) {
                    patients = [];
                }
                const serialized = JSON.stringify(patients);
                localStorage.setItem(STORAGE_KEY, serialized);
                return true;
            } catch (err) {
                console.warn('[Storage] Failed to save patient records to LocalStorage:', err);
                return false;
            }
        },

        /**
         * Loads and parses all previously stored patient records from LocalStorage.
         * 
         * @returns {Array<Object>} Array of patient records, or empty array if none found
         */
        loadPatients() {
            if (!_isAvailable()) return [];
            try {
                const raw = localStorage.getItem(STORAGE_KEY);
                if (!raw) return [];
                const parsed = JSON.parse(raw);
                return Array.isArray(parsed) ? parsed : [];
            } catch (err) {
                console.warn('[Storage] Failed to parse patient records from LocalStorage:', err);
                return [];
            }
        },

        /**
         * Clears all hospital system data from LocalStorage.
         * Invoked during complete queue reset.
         */
        clearPatients() {
            if (!_isAvailable()) return;
            try {
                localStorage.removeItem(STORAGE_KEY);
                localStorage.removeItem(LAST_TOKEN_KEY);
                console.log('[Storage] All persisted patient records and token data cleared.');
            } catch (err) {
                console.warn('[Storage] Failed to clear LocalStorage items:', err);
            }
        },

        /**
         * Saves the most recent token assigned to the local user.
         * Allows the patient dashboard to restore the token pass display upon reload.
         * 
         * @param {number|string} token Assigned token number
         */
        saveLastToken(token) {
            if (!_isAvailable() || token == null) return;
            try {
                localStorage.setItem(LAST_TOKEN_KEY, String(token));
            } catch (err) {
                console.warn('[Storage] Failed to save last assigned token:', err);
            }
        },

        /**
         * Retrieves the last assigned token number for the visiting patient.
         * 
         * @returns {number|null} Token number integer, or null if no token is recorded
         */
        getLastToken() {
            if (!_isAvailable()) return null;
            try {
                const tokenStr = localStorage.getItem(LAST_TOKEN_KEY);
                if (!tokenStr) return null;
                const token = parseInt(tokenStr, 10);
                return isNaN(token) ? null : token;
            } catch (err) {
                console.warn('[Storage] Failed to retrieve last assigned token:', err);
                return null;
            }
        },

        /**
         * Checks whether any saved patient records exist in local storage.
         * @returns {boolean}
         */
        hasSavedData() {
            const data = this.loadPatients();
            return Array.isArray(data) && data.length > 0;
        }
    };
})();

// Provide global fallback alias for environments where window.Storage constructor exists
if (typeof window !== 'undefined') {
    window.AppStorage = Storage;
    try {
        if (!window.Storage || typeof window.Storage.savePatients !== 'function') {
            window.Storage = Storage;
        }
    } catch (_) {
        // Ignore read-only window.Storage collisions in strict browsers
    }
}
