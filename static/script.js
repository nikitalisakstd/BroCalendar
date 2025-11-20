document.addEventListener('DOMContentLoaded', () => {
  const yearEl = document.getElementById('year');
  if (yearEl) yearEl.textContent = new Date().getFullYear();

  // Modal functions
  function openModal(modalId) {
    document.getElementById(modalId).style.display = 'flex';
  }

  function closeModal(modalId) {
    document.getElementById(modalId).style.display = 'none';
  }

  // Login handlers
  const loginButtons = ['login-btn-header', 'login-btn-hero', 'login-btn-cta'];
  loginButtons.forEach(btnId => {
    const btn = document.getElementById(btnId);
    if (btn) {
      btn.addEventListener('click', () => openModal('login-modal'));
    }
  });

  // Register handlers
  const registerButtons = ['register-btn-hero', 'register-btn-cta'];
  registerButtons.forEach(btnId => {
    const btn = document.getElementById(btnId);
    if (btn) {
      btn.addEventListener('click', () => openModal('register-modal'));
    }
  });

  // Login form
  const loginForm = document.getElementById('login-form-modal');
  if (loginForm) {
    loginForm.addEventListener('submit', async (e) => {
      e.preventDefault();
      const email = document.getElementById('login-email-modal').value;
      const password = document.getElementById('login-password-modal').value;
      const errorEl = document.getElementById('login-error-modal');

      try {
        const response = await fetch('/auth/login', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ email, password })
        });

        const data = await response.json();

        if (response.ok) {
          localStorage.setItem('user_data', JSON.stringify(data));
          localStorage.setItem('user_id', data.id);
          localStorage.setItem('username', data.username);
          window.location.href = '/dashboard';
        } else {
          errorEl.textContent = data.error || 'Помилка входу';
        }
      } catch (error) {
        errorEl.textContent = 'Помилка підключення до сервера';
      }
    });
  }

  // Register form
  const registerForm = document.getElementById('register-form-modal');
  if (registerForm) {
    registerForm.addEventListener('submit', async (e) => {
      e.preventDefault();
      const username = document.getElementById('register-username-modal').value;
      const email = document.getElementById('register-email-modal').value;
      const password = document.getElementById('register-password-modal').value;
      const errorEl = document.getElementById('register-error-modal');

      if (!username.startsWith('@')) {
        errorEl.textContent = 'Username повинен починатися з @';
        return;
      }

      try {
        const response = await fetch('/auth/register', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ username, email, password })
        });

        const data = await response.json();

        if (response.ok) {
          localStorage.setItem('user_data', JSON.stringify(data));
          localStorage.setItem('user_id', data.id);
          localStorage.setItem('username', data.username);
          window.location.href = '/dashboard';
        } else {
          errorEl.textContent = data.error || 'Помилка реєстрації';
        }
      } catch (error) {
        errorEl.textContent = 'Помилка підключення до сервера';
      }
    });
  }

  // Close modals on outside click
  document.querySelectorAll('.modal').forEach(modal => {
    modal.addEventListener('click', (e) => {
      if (e.target === modal) {
        modal.style.display = 'none';
      }
    });
  });

  // Make closeModal available globally
  window.closeModal = closeModal;
});
