/**
 * ============================================================================
 * FILE: app.js
 * PROJECT: Hospital Management System (HMS) - Smart Queue Management
 * PURPOSE: Main Application Controller.
 *          Orchestrates WebAssembly bridge initialization, LocalStorage hydration,
 *          hash-based SPA routing, toast notifications, UI rendering, and user
 *          interaction event listeners for patient and doctor dashboards.
 * ============================================================================
 * 
 * ACADEMIC CONCEPTS COVERED:
 * 1. Single Page Application (SPA) Architecture:
 *    - Hash-based client-side routing (#home, #patient, #book, #queue, #doctor).
 *    - Fast view switching with zero server round-trips.
 * 2. WebAssembly Lifecycle Management:
 *    - Waiting for the asynchronous WASM compilation and Emscripten runtime.
 *    - Hydrating C linked-list state from browser LocalStorage.
 * 3. State Synchronization Pattern (JS <-> C WASM):
 *    - C acts as the single source of truth for queue data structures.
 *    - JS queries WASM to derive UI views and persists state snapshots to LocalStorage.
 * 4. Defensive Frontend Programming:
 *    - XSS prevention via HTML entity escaping.
 *    - Form validation (boundary checks on age, required fields).
 *    - Preventing double submissions and managing loading states.
 * ============================================================================
 */

(() => {
    'use strict';

    // Application state tracker
    let appInitialized = false;
    let currentViewId = 'view-home';
    let isSubmitting = false;

    /* ==========================================================================
     * 1. UTILITY FUNCTIONS
     * ========================================================================== */

    /**
     * Escapes special HTML characters to prevent Cross-Site Scripting (XSS).
     * 
     * @param {string} str Raw user input string
     * @returns {string} Sanitized string
     */
    function escapeHtml(str) {
        if (str == null) return '';
        return String(str)
            .replace(/&/g, '&amp;')
            .replace(/</g, '&lt;')
            .replace(/>/g, '&gt;')
            .replace(/"/g, '&quot;')
            .replace(/'/g, '&#39;');
    }

    /**
     * Generates HTML markup for an appointment status badge.
     * 
     * @param {number} status Status code: 0 = Waiting, 1 = Called, 2 = Completed
     * @returns {string} HTML span tag with styled badge
     */
    function getStatusBadge(status) {
        switch (Number(status)) {
            case 0:
                return '<span class="badge badge-waiting">Waiting</span>';
            case 1:
                return '<span class="badge badge-called">Called</span>';
            case 2:
                return '<span class="badge badge-completed">Completed</span>';
            default:
                return '<span class="badge badge-waiting">Waiting</span>';
        }
    }

    /**
     * Displays a modern slide-in toast notification in the bottom-right corner.
     * 
     * @param {string} message The notification message to display
     * @param {'success'|'error'|'info'|'warning'} [type='info'] Notification variant
     */
    function showToast(message, type = 'info') {
        const container = document.getElementById('toast-container');
        if (!container) return;

        const toast = document.createElement('div');
        toast.className = `toast toast-${type} ${type}`;
        
        const messageSpan = document.createElement('span');
        messageSpan.className = 'toast-message';
        messageSpan.textContent = message;

        const closeBtn = document.createElement('button');
        closeBtn.className = 'toast-close';
        closeBtn.setAttribute('aria-label', 'Close notification');
        closeBtn.innerHTML = '&times;';

        toast.appendChild(messageSpan);
        toast.appendChild(closeBtn);
        container.appendChild(toast);

        // Remove toast helper with fade-out
        let removeTimeout = null;
        const removeToast = () => {
            if (removeTimeout) clearTimeout(removeTimeout);
            toast.style.opacity = '0';
            toast.style.transform = 'translateX(100%)';
            setTimeout(() => {
                if (toast.parentNode === container) {
                    container.removeChild(toast);
                }
            }, 300);
        };

        closeBtn.addEventListener('click', removeToast);

        // Auto-remove after 3.2 seconds
        removeTimeout = setTimeout(removeToast, 3200);
    }

    /* ==========================================================================
     * 2. STATE SYNCHRONIZATION
     * ========================================================================== */

    /**
     * Synchronizes the C WebAssembly state with browser LocalStorage and
     * refreshes the active dashboard view.
     */
    function syncState() {
        if (!HospitalWASM.isReady()) return;

        try {
            // Retrieve full patient snapshot from C memory
            const patients = HospitalWASM.getAllPatients();

            // Persist into LocalStorage
            Storage.savePatients(patients);

            // Refresh UI components for the current view
            refreshCurrentView();
        } catch (err) {
            console.error('[App] Error during state synchronization:', err);
        }
    }

    /* ==========================================================================
     * 3. VIEW CONTROLLERS & DATA UPDATES
     * ========================================================================== */

    /**
     * Updates statistics on the Home / Welcome view.
     */
    function updateHomeView() {
        const totalEl = document.getElementById('home-total');
        const waitingEl = document.getElementById('home-waiting');
        const completedEl = document.getElementById('home-completed');

        if (!HospitalWASM.isReady()) return;

        if (totalEl) totalEl.textContent = HospitalWASM.getTotalCount();
        if (waitingEl) waitingEl.textContent = HospitalWASM.getWaitingCount();
        if (completedEl) completedEl.textContent = HospitalWASM.getCompletedCount();
    }

    /**
     * Updates the Patient Dashboard view with active token status and queue position.
     */
    function updatePatientView() {
        const tokenDisplay = document.getElementById('token-display');
        const tokenNumberEl = document.getElementById('token-number');
        const queuePosEl = document.getElementById('queue-position');
        const patientsAheadEl = document.getElementById('patients-ahead');
        const statusTextEl = document.getElementById('patient-status-text');

        if (!tokenDisplay || !HospitalWASM.isReady()) return;

        const lastToken = Storage.getLastToken();

        if (lastToken) {
            const patient = HospitalWASM.getPatientInfo(lastToken);

            if (patient && patient.token) {
                // Reveal the official token pass card
                tokenDisplay.classList.remove('hidden');

                // Update token number
                if (tokenNumberEl) {
                    tokenNumberEl.textContent = `#${String(patient.token).padStart(3, '0')}`;
                }

                // Query C queue for current position
                const pos = HospitalWASM.getQueuePosition(patient.token);

                if (queuePosEl) {
                    if (pos > 0) {
                        queuePosEl.textContent = pos;
                    } else if (pos === 0) {
                        queuePosEl.textContent = 'Serving';
                    } else if (pos === -2) {
                        queuePosEl.textContent = 'Completed';
                    } else {
                        queuePosEl.textContent = '—';
                    }
                }

                if (patientsAheadEl) {
                    if (pos > 0) {
                        patientsAheadEl.textContent = Math.max(0, pos - 1);
                    } else {
                        patientsAheadEl.textContent = '0';
                    }
                }

                // Update status badge
                if (statusTextEl) {
                    let text = 'Waiting';
                    let badgeClass = 'status-badge badge-waiting';

                    if (patient.status === 1) {
                        text = 'Called';
                        badgeClass = 'status-badge badge-called';
                    } else if (patient.status === 2) {
                        text = 'Completed';
                        badgeClass = 'status-badge badge-completed';
                    }

                    statusTextEl.textContent = text;
                    statusTextEl.className = badgeClass;
                }
                return;
            }
        }

        // Hide token display if no active token is tracked
        tokenDisplay.classList.add('hidden');
    }

    /**
     * Updates the Public Queue Tracking table with live waiting and called patients.
     */
    function updateQueueView() {
        const tbody = document.getElementById('queue-table-body');
        const emptyMsg = document.getElementById('queue-empty-msg');

        if (!tbody || !HospitalWASM.isReady()) return;

        const allPatients = HospitalWASM.getAllPatients();

        // Queue table displays currently called patient + waiting patients in FIFO order
        const activePatients = allPatients.filter(p => p.status === 0 || p.status === 1);

        if (activePatients.length === 0) {
            tbody.innerHTML = '';
            if (emptyMsg) emptyMsg.classList.remove('hidden');
            return;
        }

        if (emptyMsg) emptyMsg.classList.add('hidden');

        let waitingPositionCounter = 1;
        const rows = activePatients.map(patient => {
            let positionDisplay;
            if (patient.status === 1) {
                positionDisplay = '<span class="badge badge-called">Serving</span>';
            } else {
                positionDisplay = `<strong>#${waitingPositionCounter++}</strong>`;
            }

            return `
                <tr>
                    <td>${positionDisplay}</td>
                    <td><strong>#${String(patient.token).padStart(3, '0')}</strong></td>
                    <td>${escapeHtml(patient.name)}</td>
                    <td>${escapeHtml(patient.department)}</td>
                    <td>${getStatusBadge(patient.status)}</td>
                </tr>
            `;
        }).join('');

        tbody.innerHTML = rows;
    }

    /**
     * Updates the Doctor Dashboard console (stat counters, current patient, upcoming table, and action buttons).
     */
    function updateDoctorView() {
        const docTotal = document.getElementById('doc-total');
        const docWaiting = document.getElementById('doc-waiting');
        const docCurrent = document.getElementById('doc-current');
        const docCompleted = document.getElementById('doc-completed');
        const currentPatientCard = document.getElementById('current-patient-info');
        const docTbody = document.getElementById('doc-queue-table-body');
        const docEmptyMsg = document.getElementById('doc-empty-msg');

        const btnCallNext = document.getElementById('btn-call-next');
        const btnComplete = document.getElementById('btn-complete');

        if (!HospitalWASM.isReady()) return;

        const allPatients = HospitalWASM.getAllPatients();
        const waitingCount = HospitalWASM.getWaitingCount();
        const completedCount = HospitalWASM.getCompletedCount();
        const totalCount = HospitalWASM.getTotalCount();

        // 1. Stat cards
        if (docTotal) docTotal.textContent = totalCount;
        if (docWaiting) docWaiting.textContent = waitingCount;
        if (docCompleted) docCompleted.textContent = completedCount;

        // Find patient currently being served (status === 1)
        const currentPatient = allPatients.find(p => p.status === 1);

        if (docCurrent) {
            docCurrent.textContent = currentPatient ? `#${String(currentPatient.token).padStart(3, '0')}` : 'None';
        }

        // 2. Active Consultation Room card
        if (currentPatientCard) {
            if (currentPatient) {
                currentPatientCard.innerHTML = `
                    <div class="current-patient-header">
                        <div class="serving-indicator">
                            <span class="live-pulse-dot"></span>
                            <span class="serving-title">ACTIVE CONSULTATION IN PROGRESS</span>
                        </div>
                        <span class="room-pill">Consultation Room #102</span>
                    </div>
                    <div class="current-patient-content">
                        <div class="serving-avatar">🩺</div>
                        <div class="serving-details">
                            <div style="display: flex; align-items: center; gap: 0.75rem; flex-wrap: wrap;">
                                <h3 class="serving-patient-name" style="margin: 0; color: var(--text);">${escapeHtml(currentPatient.name)}</h3>
                                <span class="badge badge-called">In Cabin</span>
                            </div>
                            <div style="margin-top: 0.75rem; display: flex; gap: 1.5rem; font-size: 0.9rem; color: var(--text-muted); flex-wrap: wrap;">
                                <span><strong>Token:</strong> #${String(currentPatient.token).padStart(3, '0')}</span>
                                <span><strong>Age:</strong> ${currentPatient.age} yrs</span>
                                <span><strong>Phone:</strong> ${escapeHtml(currentPatient.phone)}</span>
                                <span><strong>Department:</strong> ${escapeHtml(currentPatient.department)}</span>
                            </div>
                        </div>
                    </div>
                `;
            } else {
                currentPatientCard.innerHTML = `
                    <div class="current-patient-header">
                        <div class="serving-indicator">
                            <span class="live-pulse-dot" style="background-color: var(--text-light); box-shadow: none;"></span>
                            <span class="serving-title">CONSULTATION ROOM IDLE</span>
                        </div>
                        <span class="room-pill">Consultation Room #102</span>
                    </div>
                    <div class="current-patient-content">
                        <div class="serving-avatar">🩺</div>
                        <div class="serving-details">
                            <h3 class="serving-patient-name">No patient being served</h3>
                            <p class="serving-patient-hint">Click &ldquo;Call Next Patient&rdquo; below to advance the queue and invite the next patient into the consultation chamber.</p>
                        </div>
                    </div>
                `;
            }
        }

        // 3. Upcoming Waiting Queue Table
        const waitingPatients = allPatients.filter(p => p.status === 0);

        if (docTbody) {
            if (waitingPatients.length === 0) {
                docTbody.innerHTML = '';
                if (docEmptyMsg) docEmptyMsg.classList.remove('hidden');
            } else {
                if (docEmptyMsg) docEmptyMsg.classList.add('hidden');
                docTbody.innerHTML = waitingPatients.map(p => `
                    <tr>
                        <td><strong>#${String(p.token).padStart(3, '0')}</strong></td>
                        <td>${escapeHtml(p.name)}</td>
                        <td>${escapeHtml(p.department)}</td>
                        <td>${getStatusBadge(p.status)}</td>
                    </tr>
                `).join('');
            }
        }

        // 4. Button state management
        if (btnCallNext) {
            // Disabled if cabin is already occupied or no one is waiting
            const canCall = !currentPatient && waitingCount > 0;
            btnCallNext.style.opacity = canCall ? '1' : '0.6';
        }

        if (btnComplete) {
            // Disabled if no patient is currently in the cabin
            const canComplete = !!currentPatient;
            btnComplete.style.opacity = canComplete ? '1' : '0.6';
        }
    }

    /**
     * Refreshes the currently active view based on routing state.
     */
    function refreshCurrentView() {
        if (!HospitalWASM.isReady()) return;

        switch (currentViewId) {
            case 'view-home':
                updateHomeView();
                break;
            case 'view-patient':
                updatePatientView();
                break;
            case 'view-book':
                // Booking view static info, sync counts if needed
                break;
            case 'view-queue':
                updateQueueView();
                break;
            case 'view-doctor':
                updateDoctorView();
                break;
            default:
                updateHomeView();
                break;
        }
    }

    /* ==========================================================================
     * 4. SPA HASH-BASED ROUTER
     * ========================================================================== */

    /**
     * Routes to the specified view section by hash identifier.
     * 
     * @param {string} hash Target URL hash (e.g. '#home', '#patient')
     */
    function navigateTo(hash) {
        const cleanHash = (hash || '').trim().toLowerCase();

        const routeMap = {
            '': 'view-home',
            '#': 'view-home',
            '#home': 'view-home',
            '#patient': 'view-patient',
            '#book': 'view-book',
            '#queue': 'view-queue',
            '#doctor': 'view-doctor'
        };

        const targetViewId = routeMap[cleanHash] || 'view-home';
        currentViewId = targetViewId;

        // 1. Toggle view sections
        const allViews = document.querySelectorAll('main .view');
        allViews.forEach(view => {
            if (view.id === targetViewId) {
                view.classList.add('active');
            } else {
                view.classList.remove('active');
            }
        });

        // 2. Update navigation active state
        const navMap = {
            'view-home': 'nav-home',
            'view-patient': 'nav-patient',
            'view-book': 'nav-book',
            'view-queue': 'nav-queue',
            'view-doctor': 'nav-doctor'
        };

        const activeNavId = navMap[targetViewId];
        const allNavLinks = document.querySelectorAll('.nav-menu .nav-link');
        allNavLinks.forEach(link => {
            if (link.id === activeNavId) {
                link.classList.add('active');
            } else {
                link.classList.remove('active');
            }
        });

        // 3. Close mobile sidebar overlay upon navigation
        closeMobileSidebar();

        // 4. Scroll to top of main content
        window.scrollTo({ top: 0, behavior: 'smooth' });

        // 5. Refresh view data
        refreshCurrentView();
    }

    /**
     * Initializes hashchange and initial navigation routing.
     */
    function setupRouter() {
        window.addEventListener('hashchange', () => {
            navigateTo(window.location.hash);
        });
    }

    /* ==========================================================================
     * 5. MOBILE SIDEBAR CONTROLS
     * ========================================================================== */

    function toggleMobileSidebar() {
        const sidebar = document.getElementById('sidebar');
        const backdrop = document.getElementById('sidebar-backdrop');
        if (!sidebar) return;

        const isOpen = sidebar.classList.toggle('active');
        if (backdrop) {
            if (isOpen) {
                backdrop.classList.add('active');
            } else {
                backdrop.classList.remove('active');
            }
        }
    }

    function closeMobileSidebar() {
        const sidebar = document.getElementById('sidebar');
        const backdrop = document.getElementById('sidebar-backdrop');
        if (sidebar) sidebar.classList.remove('active');
        if (backdrop) backdrop.classList.remove('active');
    }

    /* ==========================================================================
     * 6. FORM HANDLERS & DOCTOR ACTIONS
     * ========================================================================== */

    /**
     * Handles patient registration form submission from Patient Dashboard.
     * 
     * @param {Event} e Form submission event
     */
    function handlePatientFormSubmit(e) {
        e.preventDefault();
        if (isSubmitting) return;

        const nameInput = document.getElementById('patient-name');
        const ageInput = document.getElementById('patient-age');
        const phoneInput = document.getElementById('patient-phone');
        const deptInput = document.getElementById('patient-dept');

        const name = (nameInput?.value || '').trim();
        const age = parseInt(ageInput?.value, 10);
        const phone = (phoneInput?.value || '').trim();
        const dept = (deptInput?.value || '').trim();

        // Input Validations
        if (!name) {
            showToast('Please enter the patient’s full name', 'error');
            nameInput?.focus();
            return;
        }

        if (isNaN(age) || age < 1 || age > 150) {
            showToast('Please enter a valid age between 1 and 150', 'error');
            ageInput?.focus();
            return;
        }

        if (!phone) {
            showToast('Please enter a contact phone number', 'error');
            phoneInput?.focus();
            return;
        }

        if (!dept) {
            showToast('Please select a clinical department', 'error');
            deptInput?.focus();
            return;
        }

        isSubmitting = true;

        try {
            // Call C WebAssembly function to enqueue patient
            const token = HospitalWASM.addPatient(name, age, phone, dept);

            if (token <= 0) {
                showToast('Failed to generate token. Memory or queue full.', 'error');
                isSubmitting = false;
                return;
            }

            // Save token to track this user's appointment
            Storage.saveLastToken(token);

            // Synchronize state across all modules
            syncState();

            // Reveal token pass card
            const tokenDisplay = document.getElementById('token-display');
            const tokenNumberEl = document.getElementById('token-number');
            const queuePosEl = document.getElementById('queue-position');
            const patientsAheadEl = document.getElementById('patients-ahead');
            const statusTextEl = document.getElementById('patient-status-text');

            if (tokenDisplay) tokenDisplay.classList.remove('hidden');
            if (tokenNumberEl) tokenNumberEl.textContent = `#${String(token).padStart(3, '0')}`;

            const pos = HospitalWASM.getQueuePosition(token);
            if (queuePosEl) queuePosEl.textContent = pos > 0 ? pos : '1';
            if (patientsAheadEl) patientsAheadEl.textContent = pos > 1 ? pos - 1 : '0';
            if (statusTextEl) {
                statusTextEl.textContent = 'Waiting';
                statusTextEl.className = 'status-badge badge-waiting';
            }

            // Success feedback
            showToast(`Patient registered! Assigned Token #${token}`, 'success');

            // Reset registration form
            const form = document.getElementById('patient-form');
            if (form) form.reset();
        } catch (err) {
            console.error('[App] Registration error:', err);
            showToast('Unexpected error while enqueuing patient', 'error');
        } finally {
            setTimeout(() => { isSubmitting = false; }, 300);
        }
    }

    /**
     * Handles appointment booking form submission from Book Appointment view.
     * 
     * @param {Event} e Form submission event
     */
    function handleBookFormSubmit(e) {
        e.preventDefault();
        if (isSubmitting) return;

        const nameInput = document.getElementById('book-name');
        const ageInput = document.getElementById('book-age');
        const phoneInput = document.getElementById('book-phone');
        const deptInput = document.getElementById('book-dept');

        const name = (nameInput?.value || '').trim();
        const age = parseInt(ageInput?.value, 10);
        const phone = (phoneInput?.value || '').trim();
        const dept = (deptInput?.value || '').trim();

        // Validations
        if (!name) {
            showToast('Please enter patient name for appointment booking', 'error');
            nameInput?.focus();
            return;
        }

        if (isNaN(age) || age < 1 || age > 150) {
            showToast('Please enter a valid age between 1 and 150', 'error');
            ageInput?.focus();
            return;
        }

        if (!phone) {
            showToast('Please enter a contact phone number', 'error');
            phoneInput?.focus();
            return;
        }

        if (!dept) {
            showToast('Please select a specialty department', 'error');
            deptInput?.focus();
            return;
        }

        isSubmitting = true;

        try {
            // Enqueue into C WebAssembly queue
            const token = HospitalWASM.addPatient(name, age, phone, dept);

            if (token <= 0) {
                showToast('Failed to book appointment. Queue error.', 'error');
                isSubmitting = false;
                return;
            }

            // Save token
            Storage.saveLastToken(token);

            // Sync state
            syncState();

            // Reveal booking token display
            const bookDisplay = document.getElementById('book-token-display');
            const bookTokenEl = document.getElementById('book-token-number');

            if (bookDisplay) bookDisplay.classList.remove('hidden');
            if (bookTokenEl) bookTokenEl.textContent = `#${String(token).padStart(3, '0')}`;

            showToast(`Appointment booked successfully! Token #${token}`, 'success');

            const form = document.getElementById('book-form');
            if (form) form.reset();
        } catch (err) {
            console.error('[App] Booking error:', err);
            showToast('Unexpected error during appointment booking', 'error');
        } finally {
            setTimeout(() => { isSubmitting = false; }, 300);
        }
    }

    /**
     * Handles doctor "Call Next Patient" action.
     */
    function handleCallNextPatient() {
        if (!HospitalWASM.isReady()) return;

        const res = HospitalWASM.callNextPatient();

        if (res === -1) {
            showToast('No patients waiting in queue', 'error');
        } else if (res === -2) {
            showToast('Please complete the current patient consultation first', 'error');
        } else if (res > 0) {
            showToast(`Calling Patient Token #${res} to consultation room`, 'success');
            syncState();
        } else {
            showToast('Unable to call next patient', 'error');
        }
    }

    /**
     * Handles doctor "Complete Consultation" action.
     */
    function handleCompleteCurrentPatient() {
        if (!HospitalWASM.isReady()) return;

        const res = HospitalWASM.completeCurrentPatient();

        if (res === -1) {
            showToast('No patient is currently being served', 'error');
        } else if (res > 0) {
            showToast(`Patient Token #${res} marked as Completed`, 'success');
            syncState();
        } else {
            showToast('Unable to complete patient consultation', 'error');
        }
    }

    /**
     * Handles doctor "Reset Queue" action.
     */
    function handleResetQueue() {
        if (!HospitalWASM.isReady()) return;

        const confirmed = window.confirm(
            'Are you sure you want to RESET the entire hospital queue?\n\n' +
            'This action will clear all active, waiting, and completed patient records from both WebAssembly memory and LocalStorage.'
        );

        if (!confirmed) return;

        try {
            // Wipe C linked lists
            HospitalWASM.resetQueue();

            // Clear browser persistence
            Storage.clearPatients();

            // Hide user token passes if open
            const patientTokenDisplay = document.getElementById('token-display');
            const bookTokenDisplay = document.getElementById('book-token-display');
            if (patientTokenDisplay) patientTokenDisplay.classList.add('hidden');
            if (bookTokenDisplay) bookTokenDisplay.classList.add('hidden');

            // Synchronize and update all views
            syncState();

            showToast('Hospital queue has been reset to initial state', 'info');
        } catch (err) {
            console.error('[App] Reset queue error:', err);
            showToast('Error resetting queue', 'error');
        }
    }

    /* ==========================================================================
     * 7. EVENT LISTENERS SETUP
     * ========================================================================== */

    function setupEventListeners() {
        // Patient registration form
        const patientForm = document.getElementById('patient-form');
        if (patientForm) {
            patientForm.addEventListener('submit', handlePatientFormSubmit);
        }

        // Appointment booking form
        const bookForm = document.getElementById('book-form');
        if (bookForm) {
            bookForm.addEventListener('submit', handleBookFormSubmit);
        }

        // Doctor actions
        const btnCallNext = document.getElementById('btn-call-next');
        if (btnCallNext) {
            btnCallNext.addEventListener('click', handleCallNextPatient);
        }

        const btnComplete = document.getElementById('btn-complete');
        if (btnComplete) {
            btnComplete.addEventListener('click', handleCompleteCurrentPatient);
        }

        const btnReset = document.getElementById('btn-reset');
        if (btnReset) {
            btnReset.addEventListener('click', handleResetQueue);
        }

        // Mobile sidebar toggle button
        const toggleBtn = document.getElementById('sidebar-toggle');
        if (toggleBtn) {
            toggleBtn.addEventListener('click', toggleMobileSidebar);
        }

        // Mobile backdrop click
        const backdrop = document.getElementById('sidebar-backdrop');
        if (backdrop) {
            backdrop.addEventListener('click', closeMobileSidebar);
        }

        // Close sidebar when clicking outside on mobile
        document.addEventListener('click', (e) => {
            const sidebar = document.getElementById('sidebar');
            const toggle = document.getElementById('sidebar-toggle');
            if (!sidebar || !sidebar.classList.contains('active')) return;

            if (!sidebar.contains(e.target) && (!toggle || !toggle.contains(e.target))) {
                closeMobileSidebar();
            }
        });
    }

    /* ==========================================================================
     * 8. APPLICATION BOOTSTRAPPER
     * ========================================================================== */

    /**
     * Main startup routine executed once DOM and WASM runtime are both ready.
     */
    function startApp() {
        if (appInitialized) return;

        console.log('[App] Bootstrapping MedQueue Pro Application...');

        // 1. Initialize WebAssembly C Bridge
        const wasmReady = HospitalWASM.init();
        if (!wasmReady) {
            console.error('[App] WebAssembly initialization failed. Check console.');
            showToast('Failed to initialize WebAssembly engine', 'error');
            const loadingOverlay = document.getElementById('loading-overlay');
            if (loadingOverlay) loadingOverlay.classList.add('hidden');
            return;
        }

        // 2. Hydrate C Queue from LocalStorage
        try {
            const savedPatients = Storage.loadPatients();
            if (Array.isArray(savedPatients) && savedPatients.length > 0) {
                console.log(`[App] Hydrating ${savedPatients.length} patient records into C queue...`);
                savedPatients.forEach(p => {
                    HospitalWASM.restorePatient(
                        p.name,
                        p.age,
                        p.phone,
                        p.department,
                        p.status,
                        p.token
                    );
                });
            }
        } catch (storageErr) {
            console.warn('[App] Could not restore patients from LocalStorage:', storageErr);
        }

        // 3. Setup event listeners
        setupEventListeners();

        // 4. Setup SPA hash router
        setupRouter();

        // 5. Hide loading overlay
        const loadingOverlay = document.getElementById('loading-overlay');
        if (loadingOverlay) {
            loadingOverlay.classList.add('hidden');
        }

        // 6. Navigate to initial view based on window.location.hash
        navigateTo(window.location.hash || '#home');

        // 7. Start auto-refresh interval for live queue polling (every 3 seconds)
        setInterval(refreshCurrentView, 3000);

        appInitialized = true;
        console.log('%c[App] MedQueue Pro is ready!', 'color: #2563eb; font-weight: bold;');
    }

    // Wait for DOMContentLoaded, then verify WebAssembly Module readiness
    document.addEventListener('DOMContentLoaded', () => {
        if (window.wasmReady) {
            startApp();
        } else {
            // Emscripten Module.onRuntimeInitialized will invoke this hook
            const previousOnWasmReady = window.onWasmReady;
            window.onWasmReady = () => {
                if (typeof previousOnWasmReady === 'function') {
                    try { previousOnWasmReady(); } catch (_) {}
                }
                startApp();
            };
        }
    });
})();
