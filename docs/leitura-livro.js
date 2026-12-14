(function () {
  const toggle = document.getElementById('book-toggle');
  const controls = document.getElementById('book-controls');
  const previous = document.getElementById('book-previous');
  const next = document.getElementById('book-next');
  const status = document.getElementById('book-status');
  const settings = document.getElementById('book-settings');
  const theme = document.getElementById('book-theme');
  const font = document.getElementById('book-font');
  const size = document.getElementById('book-size');
  const sizeValue = document.getElementById('book-size-value');
  let enabled = false;
  let page = 0;
  let pages = 1;
  let article;
  let observer;

  function applySettings() {
    document.body.dataset.readerTheme = theme.value;
    document.body.style.setProperty('--reader-font', font.value === 'serif' ? 'Georgia, serif' : 'Arial, sans-serif');
    document.body.style.setProperty('--reader-size', size.value + '%');
    sizeValue.textContent = size.value + '%';
    requestAnimationFrame(update);
  }

  function saveSettings() {
    applySettings();
    try {
      localStorage.setItem('cardputer-reader-settings', JSON.stringify({
        theme: theme.value, font: font.value, size: size.value
      }));
    } catch (error) {
      console.warn('Nao foi possivel guardar as preferencias de leitura:', error);
    }
  }

  try {
    const saved = JSON.parse(localStorage.getItem('cardputer-reader-settings') || 'null');
    if (saved) {
      if (['light', 'sepia', 'dark'].includes(saved.theme)) theme.value = saved.theme;
      if (['serif', 'sans'].includes(saved.font)) font.value = saved.font;
      if (/^(90|100|110|120|130|140|150)$/.test(saved.size)) size.value = saved.size;
    }
  } catch (error) {
    console.warn('Nao foi possivel carregar as preferencias de leitura:', error);
  }
  applySettings();
  theme.addEventListener('change', saveSettings);
  font.addEventListener('change', saveSettings);
  size.addEventListener('input', saveSettings);

  function pageStep() {
    const style = getComputedStyle(article);
    return article.clientWidth - parseFloat(style.paddingLeft) - parseFloat(style.paddingRight) +
      parseFloat(style.columnGap);
  }

  function update() {
    if (!enabled || !article || !article.clientWidth) return;
    const step = pageStep();
    pages = Math.max(1, Math.ceil((article.scrollWidth - article.clientWidth - 1) / step) + 1);
    page = Math.min(page, pages - 1);
    previous.disabled = page === 0;
    next.disabled = page === pages - 1;
    const chapter = (location.hash.match(/capitulos\/(\d+)-/) || [])[1];
    status.textContent = (chapter ? 'Cap. ' + chapter + ' | ' : '') +
      'Pagina ' + (page + 1) + ' de ' + pages;
    article.scrollLeft = page * step;
  }

  function move(delta) {
    page = Math.max(0, Math.min(pages - 1, page + delta));
    update();
  }

  function showElement(element) {
    if (!enabled || !article || !article.contains(element)) return;
    const left = element.getBoundingClientRect().left - article.getBoundingClientRect().left + article.scrollLeft;
    page = Math.max(0, Math.min(pages - 1, Math.floor(left / pageStep())));
    update();
  }

  function showAnchor() {
    if (!enabled || !article) return;
    const id = new URLSearchParams(location.hash.split('?')[1] || '').get('id');
    if (!id) return;
    const anchor = Array.from(article.querySelectorAll('[data-id]')).find(function (item) {
      return item.getAttribute('data-id') === id;
    });
    if (anchor) showElement(anchor);
  }

  function connect() {
    if (observer) observer.disconnect();
    article = document.getElementById('main');
    page = 0;
    if (!article || !enabled) return;
    article.querySelectorAll('pre, table').forEach(function (element) {
      if (!element.hasAttribute('tabindex')) {
        element.setAttribute('tabindex', '0');
        element.setAttribute('data-book-tabindex', '');
      }
    });
    observer = new ResizeObserver(update);
    observer.observe(article);
    requestAnimationFrame(function () {
      update();
      showAnchor();
    });
  }

  toggle.addEventListener('click', function () {
    enabled = !enabled;
    document.body.classList.toggle('book-mode', enabled);
    toggle.setAttribute('aria-pressed', String(enabled));
    toggle.textContent = enabled ? 'Leitura continua' : 'Modo livro';
    controls.hidden = !enabled;
    settings.hidden = !enabled;
    settings.open = false;
    if (enabled) {
      connect();
    } else {
      if (observer) observer.disconnect();
      if (article) {
        article.scrollLeft = 0;
        article.querySelectorAll('[data-book-tabindex]').forEach(function (element) {
          element.removeAttribute('tabindex');
          element.removeAttribute('data-book-tabindex');
        });
      }
    }
  });

  previous.addEventListener('click', function () { move(-1); });
  next.addEventListener('click', function () { move(1); });
  window.addEventListener('resize', update);
  window.addEventListener('hashchange', function () {
    requestAnimationFrame(showAnchor);
  });
  document.addEventListener('load', function (event) {
    if (article && article.contains(event.target)) update();
  }, true);
  document.addEventListener('focusin', function (event) { showElement(event.target); });
  document.addEventListener('keydown', function (event) {
    if (!enabled || event.altKey || event.ctrlKey || event.metaKey ||
        event.target.closest('input, textarea, select, pre, table, [contenteditable="true"]')) return;
    if (event.key === 'ArrowLeft' || event.key === 'ArrowRight') {
      event.preventDefault();
      move(event.key === 'ArrowLeft' ? -1 : 1);
    }
  });

  window.bookReader = { connect: connect, update: update };
}());
