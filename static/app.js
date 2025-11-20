/**
 * Global application state
 * Manages user session, current group, messages, events, and polling intervals
 */
const AppState = {
    user: null,
    currentGroupId: null,
    currentGroup: null,
    groups: [],
    messages: [],
    events: [],
    calendarEvents: [],
    requests: [],
    messagePollInterval: null,
    requestsPollInterval: null,
    currentTab: 'proposals'
};

/**
 * API helper object for making HTTP requests
 * Automatically adds authentication headers and handles errors
 */
const API = {
    baseURL: '',
    
    async request(endpoint, options = {}) {
        const headers = {
            'Content-Type': 'application/json',
            ...options.headers
        };

        if (AppState.user) {
            headers['X-User-Id'] = AppState.user.id;
        }

        try {
            const response = await fetch(`${this.baseURL}${endpoint}`, {
                ...options,
                headers
            });

            const data = await response.json();
            
            if (!response.ok) {
                throw new Error(data.error || 'Request failed');
            }

            return data;
        } catch (error) {
            console.error('API Error:', error);
            throw error;
        }
    }
};

// Auth Functions
/**
 * Handles user login authentication
 * @param {string} email - User email
 * @param {string} password - User password
 */
async function handleLogin(email, password) {
    try {
        const user = await API.request('/auth/login', {
            method: 'POST',
            body: JSON.stringify({ email, password })
        });

        AppState.user = user;
        localStorage.setItem('user_id', user.id);
        localStorage.setItem('username', user.username);
        localStorage.setItem('user_data', JSON.stringify(user));

        showDashboard();
        updateUserDisplay();
        loadGroups();
    } catch (error) {
        console.error('Login error:', error);
        showError('login-error', error.message);
    }
}

function handleLogout() {
    AppState.user = null;
    AppState.currentGroupId = null;
    AppState.currentGroup = null;
    AppState.groups = [];
    AppState.messages = [];
    AppState.events = [];
    AppState.requests = [];
    
    localStorage.removeItem('user_id');
    localStorage.removeItem('username');
    localStorage.removeItem('user_data');

    if (AppState.messagePollInterval) {
        clearInterval(AppState.messagePollInterval);
        AppState.messagePollInterval = null;
    }

    if (AppState.requestsPollInterval) {
        clearInterval(AppState.requestsPollInterval);
        AppState.requestsPollInterval = null;
    }

    showLogin();
}

/**
 * Checks if user is authenticated by reading from localStorage
 * Shows dashboard if authenticated, login form otherwise
 */
function checkAuth() {
    const userData = localStorage.getItem('user_data');
    if (userData) {
        try {
            AppState.user = JSON.parse(userData);
            showDashboard();
            updateUserDisplay();
            loadGroups();
        } catch (e) {
            console.error('Failed to parse user data:', e);
            handleLogout();
        }
    } else {
        showLogin();
    }
}

function updateUserDisplay() {
    if (AppState.user) {
        const username = AppState.user.username || '@user';
        const avatarEl = document.getElementById('user-avatar');
        const nameEl = document.getElementById('user-name');
        
        if (avatarEl) {
            avatarEl.textContent = username.charAt(1).toUpperCase() || 'U';
        }
        if (nameEl) {
            nameEl.textContent = username;
        }
    }
}

// UI Functions
function showLogin() {
    const loginScreen = document.getElementById('login-screen');
    const dashboard = document.getElementById('dashboard');
    if (loginScreen) loginScreen.style.display = 'flex';
    if (dashboard) dashboard.style.display = 'none';
}

function showDashboard() {
    const loginScreen = document.getElementById('login-screen');
    const dashboard = document.getElementById('dashboard');
    if (loginScreen) loginScreen.style.display = 'none';
    if (dashboard) dashboard.style.display = 'flex';
}

function showError(elementId, message) {
    const errorEl = document.getElementById(elementId);
    if (errorEl) {
        errorEl.textContent = message;
        setTimeout(() => {
            errorEl.textContent = '';
        }, 5000);
    }
}

// Group Functions
async function loadGroups() {
    try {
        const data = await API.request('/groups');
        AppState.groups = data.groups || [];
        renderGroups();
    } catch (error) {
        console.error('Failed to load groups:', error);
    }
}

function renderGroups() {
    const groupsList = document.getElementById('groups-list');
    groupsList.innerHTML = '';

    if (AppState.groups.length === 0) {
        groupsList.innerHTML = '<div class="empty-state"><h3>Немає груп</h3><p>Створіть або приєднайтеся до групи</p></div>';
        return;
    }

    AppState.groups.forEach(group => {
        const groupItem = document.createElement('div');
        groupItem.className = 'group-item';
        if (AppState.currentGroupId === group.id) {
            groupItem.classList.add('active');
        }
        const shortId = group.id.substring(0, 8) + '...';
        groupItem.innerHTML = `
            <div class="group-item-name">${escapeHtml(group.name)}</div>
            <div class="group-item-id">ID: ${shortId}</div>
            <div class="group-item-role">${group.role === 'admin' ? 'Адмін' : 'Учасник'}</div>
        `;
        groupItem.addEventListener('click', () => selectGroup(group.id));
        groupsList.appendChild(groupItem);
    });
}

async function createGroup(name, description) {
    try {
        const group = await API.request('/groups', {
            method: 'POST',
            body: JSON.stringify({ name, description })
        });

        await loadGroups();
        selectGroup(group.id);
        closeModal('create-group-modal');
    } catch (error) {
        alert('Помилка створення групи: ' + error.message);
    }
}

async function joinGroup(identifier) {
    try {
        // Create join request instead of direct join
        await API.request('/groups/request-join', {
            method: 'POST',
            body: JSON.stringify({ identifier })
        });

        alert('Запит на вступ відправлено. Очікуйте підтвердження від адміністратора.');
        document.getElementById('join-group-input').value = '';
    } catch (error) {
        alert('Помилка відправки запиту: ' + error.message);
    }
}

// Requests functions
async function loadRequests() {
    if (!AppState.currentGroupId || !AppState.currentGroup || AppState.currentGroup.role !== 'admin') return;

    try {
        const data = await API.request(`/groups/${AppState.currentGroupId}/requests`);
        AppState.requests = data.requests || [];
        renderRequests();
    } catch (error) {
        console.error('Failed to load requests:', error);
    }
}

function renderRequests() {
    const requestsList = document.getElementById('requests-list');
    requestsList.innerHTML = '';

    const pendingRequests = AppState.requests.filter(r => r.status === 'pending');
    
    if (pendingRequests.length === 0) {
        requestsList.innerHTML = '<div style="color: #72767d; font-size: 12px; padding: 8px;">Немає запитів</div>';
        return;
    }

    pendingRequests.forEach(request => {
        const requestEl = document.createElement('div');
        requestEl.className = 'request-item';
        requestEl.innerHTML = `
            <div class="request-user">${escapeHtml(request.username || request.user_id)}</div>
            <div class="request-actions">
                <button class="request-btn approve" onclick="handleRequest('${request.id}', 'approve')">Прийняти</button>
                <button class="request-btn reject" onclick="handleRequest('${request.id}', 'reject')">Відхилити</button>
            </div>
        `;
        requestsList.appendChild(requestEl);
    });
}

async function handleRequest(requestId, action) {
    try {
        await API.request(`/groups/${AppState.currentGroupId}/requests/${requestId}/${action}`, {
            method: 'POST'
        });

        await loadRequests();
        await loadGroups();
    } catch (error) {
        alert('Помилка обробки запиту: ' + error.message);
    }
}

// Make handleRequest available globally
window.handleRequest = handleRequest;

function selectGroup(groupId) {
    AppState.currentGroupId = groupId;
    const group = AppState.groups.find(g => g.id === groupId);
    AppState.currentGroup = group;
    
    if (group) {
        document.getElementById('group-name').textContent = group.name;
        document.getElementById('group-id-display').textContent = `ID: ${group.id}`;
        document.getElementById('chat-input').disabled = false;
        document.querySelector('#chat-form button').disabled = false;
        document.getElementById('propose-event-btn').disabled = false;
        
        // Show requests section if admin
        const requestsSection = document.getElementById('requests-section');
        if (group.role === 'admin') {
            requestsSection.style.display = 'block';
            loadRequests();
            if (AppState.requestsPollInterval) {
                clearInterval(AppState.requestsPollInterval);
            }
            AppState.requestsPollInterval = setInterval(loadRequests, 5000);
        } else {
            requestsSection.style.display = 'none';
            if (AppState.requestsPollInterval) {
                clearInterval(AppState.requestsPollInterval);
            }
        }
    }

    renderGroups();
    loadMessages();
    loadEvents();
    loadCalendar();

    // Close mobile menu after selecting group
    closeMobileMenu();

    // Show/hide create event button for admins
    const createEventBtn = document.getElementById('create-event-btn');
    if (group && group.role === 'admin') {
        createEventBtn.style.display = 'block';
        createEventBtn.disabled = false;
    } else {
        createEventBtn.style.display = 'none';
        createEventBtn.disabled = true;
    }

    // Start polling for new messages
    if (AppState.messagePollInterval) {
        clearInterval(AppState.messagePollInterval);
    }
    AppState.messagePollInterval = setInterval(loadMessages, 3000);
}

// Chat Functions
async function loadMessages() {
    if (!AppState.currentGroupId) return;

    try {
        const data = await API.request(`/groups/${AppState.currentGroupId}/messages`);
        AppState.messages = data.messages || [];
        renderMessages();
    } catch (error) {
        console.error('Failed to load messages:', error);
    }
}

function renderMessages() {
    const messagesContainer = document.getElementById('chat-messages');
    messagesContainer.innerHTML = '';

    if (AppState.messages.length === 0) {
        messagesContainer.innerHTML = '<div class="empty-state"><h3>Немає повідомлень</h3><p>Почніть розмову!</p></div>';
        return;
    }

    AppState.messages.forEach(message => {
        const messageEl = document.createElement('div');
        messageEl.className = 'message';
        
        const date = new Date(message.created_at);
        const timeStr = date.toLocaleTimeString('uk-UA', { hour: '2-digit', minute: '2-digit' });
        
        messageEl.innerHTML = `
            <div class="message-header">
                <span class="message-sender">${escapeHtml(message.sender_username)}</span>
                <span class="message-time">${timeStr}</span>
            </div>
            <div class="message-content">${escapeHtml(message.content)}</div>
        `;
        messagesContainer.appendChild(messageEl);
    });

    messagesContainer.scrollTop = messagesContainer.scrollHeight;
}

async function sendMessage(content) {
    if (!AppState.currentGroupId || !content.trim()) return;

    try {
        await API.request(`/groups/${AppState.currentGroupId}/messages`, {
            method: 'POST',
            body: JSON.stringify({ content })
        });

        document.getElementById('chat-input').value = '';
        loadMessages();
    } catch (error) {
        alert('Помилка відправки повідомлення: ' + error.message);
    }
}

// Event Functions
async function loadEvents() {
    if (!AppState.currentGroupId) return;

    try {
        const data = await API.request(`/groups/${AppState.currentGroupId}/events`);
        AppState.events = data.events || [];
        renderEvents();
    } catch (error) {
        console.error('Failed to load events:', error);
    }
}

function renderEvents() {
    const eventsList = document.getElementById('events-list');
    eventsList.innerHTML = '';

    if (AppState.events.length === 0) {
        eventsList.innerHTML = '<div class="empty-state"><h3>Немає активних подій</h3><p>Запропонуйте першу подію!</p></div>';
        return;
    }

    AppState.events.forEach(event => {
        const eventCard = document.createElement('div');
        eventCard.className = 'event-card';
        
        const startDate = new Date(event.start_time);
        const endDate = new Date(event.end_time);
        const dateStr = startDate.toLocaleDateString('uk-UA', { 
            day: 'numeric', 
            month: 'short', 
            hour: '2-digit', 
            minute: '2-digit' 
        });
        
        const voteCounts = event.vote_counts || { yes: 0, no: 0, maybe: 0 };
        const userVote = event.user_vote;
        const isAdmin = AppState.currentGroup && AppState.currentGroup.role === 'admin';

        eventCard.innerHTML = `
            <div class="event-title">${escapeHtml(event.title)}</div>
            <div class="event-time">${dateStr}</div>
            ${event.description ? `<div style="font-size: 12px; color: #b9bbbe; margin-bottom: 8px;">${escapeHtml(event.description)}</div>` : ''}
            <div class="event-votes">
                <button class="vote-btn yes ${userVote === 'yes' ? 'active' : ''}" 
                        data-event-id="${event.id}" data-vote="yes">
                    Так (${voteCounts.yes})
                </button>
                <button class="vote-btn maybe ${userVote === 'maybe' ? 'active' : ''}" 
                        data-event-id="${event.id}" data-vote="maybe">
                    Можливо (${voteCounts.maybe})
                </button>
                <button class="vote-btn no ${userVote === 'no' ? 'active' : ''}" 
                        data-event-id="${event.id}" data-vote="no">
                    Ні (${voteCounts.no})
                </button>
            </div>
            <div class="vote-counts">
                <span>✅ ${voteCounts.yes}</span>
                <span>❓ ${voteCounts.maybe}</span>
                <span>❌ ${voteCounts.no}</span>
            </div>
            ${isAdmin ? `<button class="finalize-btn" data-event-id="${event.id}">Завершити голосування</button>` : ''}
        `;

        // Add vote button listeners
        eventCard.querySelectorAll('.vote-btn').forEach(btn => {
            btn.addEventListener('click', async () => {
                const eventId = btn.dataset.eventId;
                const voteStatus = btn.dataset.vote;
                await voteOnEvent(eventId, voteStatus);
            });
        });

        // Add finalize button listener
        const finalizeBtn = eventCard.querySelector('.finalize-btn');
        if (finalizeBtn) {
            finalizeBtn.addEventListener('click', async () => {
                const eventId = finalizeBtn.dataset.eventId;
                await finalizeEvent(eventId);
            });
        }

        eventsList.appendChild(eventCard);
    });
}

/**
 * Proposes a new event for group voting
 * Creates an event proposal that requires voting before being confirmed
 * 
 * @param {string} title - Event title
 * @param {string} startTime - Event start time (datetime-local format)
 * @param {string} endTime - Event end time (datetime-local format)
 * @param {string} description - Event description (optional)
 */
async function proposeEvent(title, startTime, endTime, description) {
    if (!AppState.currentGroupId) return;

    try {
        // Convert datetime-local to ISO format for API
        const startISO = new Date(startTime).toISOString();
        const endISO = new Date(endTime).toISOString();

        await API.request('/events', {
            method: 'POST',
            body: JSON.stringify({
                title,
                start_time: startISO,
                end_time: endISO,
                description,
                is_group_proposal: true,
                group_id: AppState.currentGroupId,
                is_confirmed: false  // Requires voting before confirmation
            })
        });

        closeModal('propose-event-modal');
        loadEvents();
    } catch (error) {
        alert('Помилка створення події: ' + error.message);
    }
}

/**
 * Creates a confirmed event directly (admin only)
 * Bypasses voting and adds event directly to calendar
 * Only available to group admins
 * 
 * @param {string} title - Event title
 * @param {string} startTime - Event start time (datetime-local format)
 * @param {string} endTime - Event end time (datetime-local format)
 * @param {string} description - Event description (optional)
 */
async function createEventDirectly(title, startTime, endTime, description) {
    if (!AppState.currentGroupId) return;

    try {
        // Convert datetime-local to ISO format for API
        const startISO = new Date(startTime).toISOString();
        const endISO = new Date(endTime).toISOString();

        await API.request('/events', {
            method: 'POST',
            body: JSON.stringify({
                title,
                start_time: startISO,
                end_time: endISO,
                description,
                is_group_proposal: true,
                group_id: AppState.currentGroupId,
                is_confirmed: true  // Directly confirmed, bypasses voting
            })
        });

        closeModal('create-event-modal');
        loadCalendar();
        loadEvents();
    } catch (error) {
        alert('Помилка створення події: ' + error.message);
    }
}

async function voteOnEvent(eventId, voteStatus) {
    try {
        await API.request('/events/vote', {
            method: 'POST',
            body: JSON.stringify({
                event_id: eventId,
                vote_status: voteStatus
            })
        });

        loadEvents();
    } catch (error) {
        alert('Помилка голосування: ' + error.message);
    }
}

/**
 * Finalizes an event proposal and adds it to the calendar
 * Changes event from proposal (is_group_proposal=true, is_confirmed=false)
 * to confirmed event (is_group_proposal=false, is_confirmed=true)
 * Only available to group admins
 * 
 * @param {string} eventId - ID of the event to finalize
 */
async function finalizeEvent(eventId) {
    if (!confirm('Завершити голосування та додати подію в календар?')) {
        return;
    }

    try {
        await API.request(`/events/${eventId}/finalize`, {
            method: 'POST'
        });

        alert('Подію додано в календар!');
        loadEvents();
        loadCalendar();
    } catch (error) {
        alert('Помилка завершення голосування: ' + error.message);
    }
}

async function loadCalendar() {
    if (!AppState.currentGroupId) return;

    try {
        const data = await API.request(`/groups/${AppState.currentGroupId}/calendar`);
        AppState.calendarEvents = data.events || [];
        renderCalendar();
    } catch (error) {
        console.error('Failed to load calendar:', error);
    }
}

function renderCalendar() {
    const calendarList = document.getElementById('calendar-list');
    calendarList.innerHTML = '';

    if (AppState.calendarEvents.length === 0) {
        calendarList.innerHTML = `<div class="empty-state"><h3>Немає подій в календарі</h3><p>Події з'являться після завершення голосування</p></div>`;
        return;
    }

    AppState.calendarEvents.forEach(event => {
        const eventCard = document.createElement('div');
        eventCard.className = 'calendar-event';
        
        const startDate = new Date(event.start_time);
        const endDate = new Date(event.end_time);
        const dateStr = startDate.toLocaleDateString('uk-UA', { 
            day: 'numeric', 
            month: 'short', 
            year: 'numeric',
            hour: '2-digit', 
            minute: '2-digit' 
        });
        const endStr = endDate.toLocaleTimeString('uk-UA', { 
            hour: '2-digit', 
            minute: '2-digit' 
        });

        eventCard.innerHTML = `
            <div class="calendar-event-title">${escapeHtml(event.title)}</div>
            <div class="calendar-event-time">${dateStr} - ${endStr}</div>
            ${event.description ? `<div class="calendar-event-description">${escapeHtml(event.description)}</div>` : ''}
        `;

        calendarList.appendChild(eventCard);
    });
}

// Modal Functions
function openModal(modalId) {
    document.getElementById(modalId).classList.add('active');
}

function closeModal(modalId) {
    document.getElementById(modalId).classList.remove('active');
}

// Utility Functions
function escapeHtml(text) {
    const div = document.createElement('div');
    div.textContent = text;
    return div.innerHTML;
}

// Mobile menu functions
function openMobileMenu() {
    const sidebar = document.getElementById('sidebar');
    const overlay = document.getElementById('mobile-overlay');
    if (sidebar && overlay) {
        sidebar.classList.add('mobile-open');
        overlay.classList.add('active');
        document.body.style.overflow = 'hidden';
    }
}

function closeMobileMenu() {
    const sidebar = document.getElementById('sidebar');
    const overlay = document.getElementById('mobile-overlay');
    if (sidebar && overlay) {
        sidebar.classList.remove('mobile-open');
        overlay.classList.remove('active');
        document.body.style.overflow = '';
    }
}

// Event Listeners
document.addEventListener('DOMContentLoaded', () => {
    // Mobile menu handlers
    const mobileMenuBtn = document.getElementById('mobile-menu-btn');
    const closeSidebarBtn = document.getElementById('close-sidebar-btn');
    const mobileOverlay = document.getElementById('mobile-overlay');
    
    if (mobileMenuBtn) {
        mobileMenuBtn.addEventListener('click', openMobileMenu);
    }
    
    if (closeSidebarBtn) {
        closeSidebarBtn.addEventListener('click', closeMobileMenu);
    }
    
    if (mobileOverlay) {
        mobileOverlay.addEventListener('click', closeMobileMenu);
    }

    // Close mobile menu when clicking on a group
    const groupsList = document.getElementById('groups-list');
    if (groupsList) {
        groupsList.addEventListener('click', (e) => {
            if (e.target.closest('.group-item')) {
                // Small delay to allow group selection to process
                setTimeout(closeMobileMenu, 100);
            }
        });
    }

    // Login form (on dashboard page)
    const loginForm = document.getElementById('login-form');
    if (loginForm) {
        loginForm.addEventListener('submit', async (e) => {
            e.preventDefault();
            const email = document.getElementById('login-email').value;
            const password = document.getElementById('login-password').value;
            await handleLogin(email, password);
        });
    }

    // Logout
    document.getElementById('logout-btn').addEventListener('click', handleLogout);

    // Create group
    document.getElementById('create-group-btn').addEventListener('click', () => {
        openModal('create-group-modal');
    });

    document.getElementById('create-group-form').addEventListener('submit', async (e) => {
        e.preventDefault();
        const name = document.getElementById('group-name-input').value;
        const description = document.getElementById('group-desc-input').value;
        await createGroup(name, description);
    });

    document.getElementById('cancel-create-group').addEventListener('click', () => {
        closeModal('create-group-modal');
    });

    // Join group
    document.getElementById('join-group-btn').addEventListener('click', async () => {
        const identifier = document.getElementById('join-group-input').value.trim();
        if (identifier) {
            await joinGroup(identifier);
        }
    });

    document.getElementById('join-group-input').addEventListener('keypress', async (e) => {
        if (e.key === 'Enter') {
            const identifier = e.target.value.trim();
            if (identifier) {
                await joinGroup(identifier);
            }
        }
    });

    // Chat
    document.getElementById('chat-form').addEventListener('submit', async (e) => {
        e.preventDefault();
        const content = document.getElementById('chat-input').value.trim();
        if (content) {
            await sendMessage(content);
        }
    });

    // Propose event
    document.getElementById('propose-event-btn').addEventListener('click', () => {
        openModal('propose-event-modal');
    });

    document.getElementById('propose-event-form').addEventListener('submit', async (e) => {
        e.preventDefault();
        const title = document.getElementById('event-title-input').value;
        const startTime = document.getElementById('event-start-input').value;
        const endTime = document.getElementById('event-end-input').value;
        const description = document.getElementById('event-desc-input').value;
        await proposeEvent(title, startTime, endTime, description);
    });

    document.getElementById('cancel-propose-event').addEventListener('click', () => {
        closeModal('propose-event-modal');
    });

    // Create event directly (admin only)
    document.getElementById('create-event-btn').addEventListener('click', () => {
        openModal('create-event-modal');
    });

    document.getElementById('create-event-form').addEventListener('submit', async (e) => {
        e.preventDefault();
        const title = document.getElementById('create-event-title-input').value;
        const startTime = document.getElementById('create-event-start-input').value;
        const endTime = document.getElementById('create-event-end-input').value;
        const description = document.getElementById('create-event-desc-input').value;
        await createEventDirectly(title, startTime, endTime, description);
    });

    document.getElementById('cancel-create-event').addEventListener('click', () => {
        closeModal('create-event-modal');
    });

    // Tab switching
    document.querySelectorAll('.tab-btn').forEach(btn => {
        btn.addEventListener('click', () => {
            const tab = btn.dataset.tab;
            AppState.currentTab = tab;
            
            // Update active state
            document.querySelectorAll('.tab-btn').forEach(b => b.classList.remove('active'));
            btn.classList.add('active');
            
            // Show/hide content
            if (tab === 'proposals') {
                document.getElementById('events-list').style.display = 'block';
                document.getElementById('calendar-list').style.display = 'none';
            } else {
                document.getElementById('events-list').style.display = 'none';
                document.getElementById('calendar-list').style.display = 'block';
                loadCalendar();
            }
        });
    });

    // Check authentication on load
    checkAuth();

    // Handle window resize
    let resizeTimer;
    window.addEventListener('resize', () => {
        clearTimeout(resizeTimer);
        resizeTimer = setTimeout(() => {
            // Close mobile menu if window becomes large enough
            if (window.innerWidth > 768) {
                closeMobileMenu();
            }
        }, 250);
    });

    // Close mobile menu on escape key
    document.addEventListener('keydown', (e) => {
        if (e.key === 'Escape') {
            closeMobileMenu();
        }
    });
});

