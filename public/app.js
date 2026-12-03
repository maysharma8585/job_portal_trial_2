const API = location.port === '5500' ? 'http://127.0.0.1:8080/api' : '/api';
const state = { token: sessionStorage.getItem('lb_token') || '', user: null, jobs: [], job: null };
const $ = (s) => document.querySelector(s);
const esc = (s) =>
  String(s ?? '').replace(
    /[&<>"']/g,
    (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]
  );
const categories = [
  'Software & IT',
  'Healthcare',
  'Finance & Accounting',
  'Marketing',
  'Marketing & Communications',
  'Engineering & Manufacturing',
  'Education',
  'Human Resources',
  'Design & Product',
  'Logistics & Operations',
  'Customer Service',
];
const previewJobs = [
  ['C++ Backend Engineer', 'Software & IT', 'Bengaluru, Hybrid', 'Full-time', 'INR 18-26 LPA', 'Build reliable C++ services and APIs with SQL, profiling tools, code reviews, and a small product team.'],
  ['Frontend Developer', 'Software & IT', 'Remote, India', 'Full-time', 'INR 12-18 LPA', 'Create accessible interfaces with JavaScript, CSS, and thoughtful interaction design.'],
  ['Registered Nurse', 'Healthcare', 'Mumbai, On-site', 'Full-time', 'INR 6-9 LPA', 'Coordinate patient care and maintain clear clinical records across rotating shifts.'],
  ['Clinical Operations Coordinator', 'Healthcare', 'Pune, Hybrid', 'Full-time', 'INR 7-10 LPA', 'Support clinic scheduling, patient communication, and quality improvement projects.'],
  ['Financial Analyst', 'Finance & Accounting', 'Gurugram, Hybrid', 'Full-time', 'INR 10-15 LPA', 'Prepare forecasts and help business partners make informed investment decisions.'],
  ['Accounts Payable Specialist', 'Finance & Accounting', 'Chennai, On-site', 'Full-time', 'INR 5-8 LPA', 'Manage vendor invoices, reconcile statements, and improve month-end processes.'],
  ['Digital Marketing Manager', 'Marketing', 'Remote, India', 'Full-time', 'INR 12-17 LPA', 'Plan measurable campaigns across search, social, and lifecycle channels.'],
  ['Content Marketing Associate', 'Marketing & Communications', 'Delhi, Hybrid', 'Full-time', 'INR 7-10 LPA', 'Produce useful articles, newsletters, and campaign content with subject matter experts.'],
  ['Mechanical Design Engineer', 'Engineering & Manufacturing', 'Ahmedabad, On-site', 'Full-time', 'INR 9-14 LPA', 'Develop production-ready mechanical designs and review prototypes.'],
  ['Civil Site Engineer', 'Engineering & Manufacturing', 'Hyderabad, On-site', 'Contract', 'INR 8-12 LPA', 'Coordinate site activities and track safety, quality, and delivery milestones.'],
  ['Secondary School Science Teacher', 'Education', 'Jaipur, On-site', 'Full-time', 'INR 5-8 LPA', 'Plan engaging science lessons and support different learning needs.'],
  ['Learning Experience Designer', 'Education', 'Remote, India', 'Contract', 'INR 9-13 LPA', 'Turn complex material into clear online learning experiences.'],
  ['People Operations Partner', 'Human Resources', 'Bengaluru, Hybrid', 'Full-time', 'INR 12-18 LPA', 'Support hiring, onboarding, employee relations, and practical people processes.'],
  ['UX Product Designer', 'Design & Product', 'Mumbai, Hybrid', 'Full-time', 'INR 14-20 LPA', 'Research user needs and prototype clear product experiences with engineers.'],
  ['Supply Chain Planner', 'Logistics & Operations', 'Pune, On-site', 'Full-time', 'INR 8-12 LPA', 'Balance demand and inventory, coordinate suppliers, and track delivery performance.'],
  ['Customer Support Specialist', 'Customer Service', 'Remote, India', 'Full-time', 'INR 5-7 LPA', 'Resolve product questions with care and share recurring feedback with product teams.'],
].map(([title, category, location, job_type, salary, description], index) => ({
  id: String(index + 1),
  title,
  category,
  location,
  job_type,
  salary,
  description,
  company: 'Launchboard Sample Employers',
  employer: 'Launchboard Sample Employers',
  status: 'published',
}));
let toastTimer;
function toast(message) {
  const el = $('#toast');
  el.textContent = message;
  el.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => el.classList.remove('show'), 5200);
}
async function api(path, options = {}) {
  if (
    location.hostname === 'jobportaltrial2-public.vercel.app' &&
    (!options.method || options.method === 'GET')
  ) {
    const detail = path.match(/^\/jobs\/(\d+)$/);
    if (detail) {
      const job = previewJobs.find((item) => item.id === detail[1]);
      if (job) return { job };
    }
    if (path === '/jobs' || path.startsWith('/jobs?')) {
      const query = new URLSearchParams(path.split('?')[1] || '');
      const matches = previewJobs.filter((job) => {
        const words = `${job.title} ${job.company} ${job.description}`.toLowerCase();
        return (
          (!query.get('q') || words.includes(query.get('q').toLowerCase())) &&
          (!query.get('location') || job.location.toLowerCase().includes(query.get('location').toLowerCase())) &&
          (!query.get('type') || job.job_type === query.get('type')) &&
          (!query.get('category') || job.category === query.get('category'))
        );
      });
      return { jobs: matches };
    }
  }
  const headers = {
    'Content-Type': 'application/json',
    ...(state.token ? { Authorization: `Bearer ${state.token}` } : {}),
  };
  let res;
  try {
    res = await fetch(API + path, { ...options, headers: { ...headers, ...options.headers } });
  } catch {
    throw new Error('Could not reach the server. Confirm Launchboard is running.');
  }
  const raw = await res.text();
  let data = {};
  try {
    data = raw ? JSON.parse(raw) : {};
  } catch {
    data.error = raw
      ? `Server returned ${res.status}: ${raw.slice(0, 240)}`
      : `Server returned ${res.status} without an error message.`;
  }
  if (!res.ok) throw new Error(data.error || `Request failed (${res.status}).`);
  return data;
}
function activeNav() {
  const p = location.pathname;
  document
    .querySelectorAll('[data-nav]')
    .forEach((a) =>
      a.classList.toggle(
        'active',
        p === '/jobs' || p.startsWith('/jobs/')
          ? a.dataset.nav === 'jobs'
          : p === '/employer'
            ? a.dataset.nav === 'employer'
            : p === '/candidate' || p === '/resume'
              ? a.dataset.nav === 'candidate'
              : false
      )
    );
}
function clearSession() {
  sessionStorage.removeItem('lb_token');
  state.token = '';
  state.user = null;
  location.href = '/';
}
function updateNav() {
  const n = $('#navActions');
  if (!state.user) {
    n.innerHTML =
      '<a class="text-link" href="/login">Sign in</a><a class="button button-primary button-small" href="/signup">Create account</a>';
    return;
  }
  const items =
    state.user.role === 'candidate'
      ? '<a href="/candidate">My applications</a><a href="/resume">Profile &amp; resume</a>'
      : state.user.role === 'employer'
        ? '<a href="/employer">Employer dashboard</a>'
        : '<a href="/admin">Admin dashboard</a>';
  n.innerHTML = `<span class="welcome-user">${esc(state.user.name.split(' ')[0])}</span><div class="user-nav">${items}</div><button class="button button-outline button-small" id="logoutBtn">Sign out</button>`;
  $('#logoutBtn').onclick = async () => {
    try {
      await api('/auth/logout', { method: 'POST' });
    } catch {}
    clearSession();
  };
}
function revealElements(root = $('#appMain')) {
  if (!root) return;
  const elements = root.querySelectorAll('.reveal:not(.revealed)');
  if (!elements.length) return;
  if (!('IntersectionObserver' in window)) {
    elements.forEach((el) => el.classList.add('revealed'));
    return;
  }
  if (!state.revealObserver)
    state.revealObserver = new IntersectionObserver(
      (entries) =>
        entries.forEach((entry) => {
          if (entry.isIntersecting) {
            entry.target.classList.add('revealed');
            state.revealObserver.unobserve(entry.target);
          }
        }),
      { threshold: 0.08, rootMargin: '0px 0px -24px 0px' }
    );
  elements.forEach((el) => state.revealObserver.observe(el));
}
function shell(content) {
  $('#appMain').innerHTML = content;
  $('#appMain').classList.remove('view-enter');
  void $('#appMain').offsetWidth;
  $('#appMain').classList.add('view-enter');
  revealElements();
  $('#appMain').focus({ preventScroll: true });
}
function pageError(title, error) {
  return `<div class="page-container"><div class="page-error"><h2>${esc(title)}</h2><p>${esc(error)}</p><a class="button button-outline" href="/">Back to home</a></div></div>`;
}
function companyMark(name) {
  return esc(
    (name || 'L')
      .split(/\s+/)
      .map((w) => w[0])
      .slice(0, 2)
      .join('')
      .toUpperCase()
  );
}
function jobCard(j) {
  return `<article class="job-card reveal"><div class="job-card-top"><span class="company-mark">${companyMark(j.company)}</span><div><h3 class="job-title"><a href="/jobs/${encodeURIComponent(j.id)}">${esc(j.title)}</a></h3><div class="job-company">${esc(j.company)} <span class="muted-dot">/</span> ${esc(j.employer || 'Hiring team')}</div></div></div><div class="job-meta"><span>${esc(j.location)}</span><span>${esc(j.job_type)}</span>${j.salary ? `<span>${esc(j.salary)}</span>` : ''}</div><p class="job-summary">${esc(j.description)}</p><div class="job-card-bottom"><div class="tag-row"><span class="tag">${esc(j.category || 'Other')}</span><span class="tag">${esc(j.job_type)}</span></div><a class="section-link" href="/jobs/${encodeURIComponent(j.id)}">View details</a></div></article>`;
}
function searchMarkup(home = false, filters = {}) {
  return `<form class="search-panel ${home ? 'home-search' : ''}" id="searchForm"><label class="search-control"><span aria-hidden="true" class="field-prefix">Job</span><input name="q" value="${esc(filters.q || '')}" placeholder="Job title, skill or company" aria-label="Job title, skill or company"></label><label class="search-control"><span aria-hidden="true" class="field-prefix">In</span><input name="location" value="${esc(filters.location || '')}" placeholder="City or remote" aria-label="Location"></label><button class="button button-primary" type="submit">Search jobs</button></form>`;
}
async function loadJobs(filters = {}) {
  const q = new URLSearchParams();
  for (const k of ['q', 'location', 'type', 'category']) if (filters[k]) q.set(k, filters[k]);
  const d = await api('/jobs?' + q.toString());
  return d.jobs || [];
}
function bindSearch() {
  const f = $('#searchForm');
  if (!f) return;
  f.onsubmit = (e) => {
    e.preventDefault();
    const data = new FormData(f),
      q = new URLSearchParams();
    for (const k of ['q', 'location']) if (data.get(k)) q.set(k, data.get(k));
    const cat = $('#categoryFilter')?.value,
      type = $('#typeFilter')?.value;
    if (cat) q.set('category', cat);
    if (type) q.set('type', type);
    location.href = '/jobs' + (q.size ? '?' + q.toString() : '');
  };
}
async function renderHome() {
  const content = `<div class="page-container"><section class="home-intro reveal"><div class="intro-copy"><div class="eyebrow">A job search that gets to the point</div><h1>Good work starts with a good fit.</h1><p>Search opportunities across industries, see the details that matter and keep your applications in one place.</p>${searchMarkup(true)}<div class="stat-strip"><div class="stat-item"><strong>16</strong><span>sample roles to explore</span></div><div class="stat-item"><strong>11</strong><span>career fields</span></div><div class="stat-item"><strong>One place</strong><span>for your job search</span></div></div></div></section><section class="section-block reveal"><div class="section-heading"><div><div class="eyebrow">Explore by field</div><h2>Where would you like to work?</h2></div><a class="section-link" href="/jobs">All jobs</a></div><div class="category-grid">${categories.map((c) => `<a class="category-link reveal" href="/jobs?category=${encodeURIComponent(c)}">${esc(c)} <span>Explore jobs </span></a>`).join('')}</div></section><section class="section-block reveal"><div class="section-heading"><div><div class="eyebrow">Updated sample listings</div><h2>Roles to get you started</h2><p>Use these examples to explore search and application flows.</p></div><a class="section-link" href="/jobs">Browse all roles </a></div><div class="job-results" id="homeJobs"><div class="page-loading">Loading jobs...</div></div><div class="sample-banner">Sample job listings are included for local testing. Employers can add their own roles from the employer dashboard.</div></section><section class="section-block employer-callout"><div><div class="eyebrow">For hiring teams</div><h2>Find the people who will move your work forward.</h2><p>Post a role, review applications, and keep your hiring team organised.</p></div><a class="button button-secondary" href="/employer">Employer dashboard</a></section></div>`;
  shell(content);
  bindSearch();
  try {
    state.jobs = await loadJobs();
    $('#homeJobs').innerHTML =
      state.jobs.slice(0, 4).map(jobCard).join('') ||
      '<div class="results-empty">No roles have been posted yet.</div>';
    revealElements($('#homeJobs'));
  } catch (e) {
    $('#homeJobs').innerHTML = `<div class="results-empty">${esc(e.message)}</div>`;
  }
}
async function renderJobs() {
  const params = new URLSearchParams(location.search),
    filters = {
      q: params.get('q') || '',
      location: params.get('location') || '',
      type: params.get('type') || '',
      category: params.get('category') || '',
    };
  shell(
    `<div class="page-container"><div class="breadcrumb"><a href="/">Home</a><span>/</span>Find jobs</div><div class="result-toolbar"><div><h1>Find your next role</h1><p class="muted-copy">Search across teams, locations and career fields.</p></div><span class="count-chip" id="jobCount">Loading</span></div>${searchMarkup(false, filters)}<div class="job-layout listing-layout"><aside class="filter-card"><div class="filter-title-row"><h2>Refine results</h2><button class="clear-button" id="clearFilters">Clear all</button></div><div class="filter-group"><h3>Career field</h3><select id="categoryFilter" class="filter-select"><option value="">All fields</option>${categories.map((c) => `<option ${filters.category === c ? 'selected' : ''}>${esc(c)}</option>`).join('')}</select></div><div class="filter-group"><h3>Job type</h3><select id="typeFilter" class="filter-select"><option value="">Any type</option>${['Full-time', 'Part-time', 'Contract', 'Internship'].map((c) => `<option ${filters.type === c ? 'selected' : ''}>${c}</option>`).join('')}</select></div><div class="filter-group"><h3>Work location</h3><p class="filter-note">Use the location search to find remote, hybrid, or on-site roles.</p></div></aside><section class="job-results"><p class="results-caption" id="resultsCaption">Loading roles...</p><div class="job-results" id="jobsList"></div></section></div><div class="sample-banner">Example listings are provided for local testing and can be replaced with your own employer posts.</div></div>`
  );
  bindSearch();
  $('#clearFilters').onclick = () => (location.href = '/jobs');
  try {
    state.jobs = await loadJobs(filters);
    $('#jobCount').textContent = String(state.jobs.length);
    $('#resultsCaption').textContent =
      `${state.jobs.length} ${state.jobs.length === 1 ? 'role' : 'roles'} found`;
    $('#jobsList').innerHTML =
      state.jobs.map(jobCard).join('') ||
      '<div class="results-empty">No jobs match those filters. Try a broader search.</div>';
    revealElements($('#jobsList'));
  } catch (e) {
    $('#resultsCaption').textContent = 'Could not load roles';
    $('#jobsList').innerHTML =
      `<div class="results-empty">${esc(e.message)} <a href="/jobs">Try again</a></div>`;
  }
}
async function renderJobDetail(id) {
  shell('<div class="page-container page-loading">Loading job details...</div>');
  try {
    const d = await api(`/jobs/${encodeURIComponent(id)}`),
      j = d.job;
    state.job = j;
    shell(
      `<div class="page-container"><div class="breadcrumb"><a href="/">Home</a><span>/</span><a href="/jobs">Find jobs</a><span>/</span>${esc(j.title)}</div><div class="detail-grid"><article class="detail-card"><div class="detail-head"><span class="company-mark">${companyMark(j.company)}</span><div><h1>${esc(j.title)}</h1><div class="job-company">${esc(j.company)} <span class="muted-dot"></span> ${esc(j.employer || 'Hiring team')}</div><div class="job-meta detail-meta"><span>${esc(j.location)}</span><span>${esc(j.job_type)}</span>${j.salary ? `<span>${esc(j.salary)}</span>` : ''}</div><div class="tag-row detail-tags"><span class="tag">${esc(j.category || 'Other')}</span></div></div></div><section class="detail-section"><h2>About this role</h2><p>${esc(j.description)}</p></section><section class="detail-section"><h2>Role overview</h2><p>Career field: ${esc(j.category || 'Other')}\nWork type: ${esc(j.job_type)}\nLocation: ${esc(j.location)}</p></section></article><aside class="detail-card apply-card"><h2>Interested in this role?</h2><p>Send your application and a short note to the hiring team.</p><div class="notice">Your profile and resume details can be reviewed by the employer when you apply.</div><button class="button button-primary" id="applyButton">Apply for this job</button><a class="button button-outline" href="/jobs">Back to search</a></aside></div></div>`
    );
    $('#applyButton').onclick = () => openApply(j);
  } catch (e) {
    shell(pageError('We could not open this role', e.message));
  }
}
function openApply(job) {
  if (!state.user) {
    location.href = '/login?next=' + encodeURIComponent(location.pathname);
    return;
  }
  if (state.user.role !== 'candidate') {
    toast('Apply using a candidate account.');
    return;
  }
  const dialog = document.createElement('dialog');
  dialog.className = 'dialog';
  dialog.innerHTML = `<div class="dialog-head"><h2>Apply: ${esc(job.title)}</h2><button class="dialog-close" aria-label="Close">Close</button></div><p class="muted-copy">${esc(job.company)}  ${esc(job.location)}</p><form id="applyForm"><label class="form-field">Note to the hiring team<textarea name="cover_letter" required minlength="20" rows="6" placeholder="Tell the team why this role interests you."></textarea></label><button class="button button-primary" type="submit">Send application</button></form>`;
  document.body.append(dialog);
  dialog.querySelector('.dialog-close').onclick = () => dialog.close();
  dialog.addEventListener('close', () => dialog.remove(), { once: true });
  dialog.showModal();
  dialog.querySelector('#applyForm').onsubmit = async (e) => {
    e.preventDefault();
    try {
      await api(`/jobs/${job.id}/apply`, {
        method: 'POST',
        body: JSON.stringify({ cover_letter: new FormData(e.currentTarget).get('cover_letter') }),
      });
      dialog.close();
      toast('Application submitted.');
    } catch (err) {
      toast(err.message);
    }
  };
}
function dashboardHeader(title, copy, actions = '') {
  return `<div class="page-container"><div class="breadcrumb"><a href="/">Home</a><span>/</span>${esc(title)}</div><div class="dashboard-title"><div><div class="eyebrow">${esc(title)}</div><h1>${esc(copy)}</h1></div>${actions}</div>`;
}
function requireRole(role) {
  if (!state.user) {
    const next = encodeURIComponent(location.pathname + location.search),
      signup = role === 'employer' ? `/signup?role=employer&next=${next}` : `/signup?next=${next}`;
    shell(
      `<div class="page-container"><div class="notice"><h2>Sign in to continue</h2><p>This section needs a ${role} account.</p><a class="button button-outline" href="/login?next=${next}">Sign in</a> <a class="button button-primary" href="${signup}">Create a ${role} account</a></div></div>`
    );
    return false;
  }
  if (state.user.role !== role) {
    const home =
      state.user.role === 'employer'
        ? '/employer'
        : state.user.role === 'admin'
          ? '/admin'
          : '/candidate';
    shell(
      `<div class="page-container"><div class="notice"><h2>This section is for ${role} accounts</h2><p>You are signed in as a ${esc(state.user.role)}. Continue to your dashboard, or sign out to use a different account.</p><a class="button button-outline" href="${home}">Open my dashboard</a> <button class="button button-primary" id="switchAccount">Sign out &amp; switch account</button></div></div>`
    );
    $('#switchAccount').onclick = async () => {
      try {
        await api('/auth/logout', { method: 'POST' });
      } catch {}
      sessionStorage.removeItem('lb_token');
      state.token = '';
      state.user = null;
      location.href = role === 'employer' ? '/signup?role=employer&next=%2Femployer' : '/signup';
    };
    return false;
  }
  return true;
}
async function renderCandidate() {
  if (!requireRole('candidate')) return;
  try {
    const d = await api('/applications'),
      apps = d.applications || [];
    shell(
      `${dashboardHeader('Candidate centre', 'Welcome, ' + state.user.name, '<a class="button button-primary" href="/resume">Build your resume</a>')}<nav class="dashboard-tabs"><a class="active" href="/candidate">Applications</a><a href="/resume">Profile &amp; resume</a><a href="/jobs">Find more jobs</a></nav><div class="job-results">${apps.map((a) => `<article class="job-card application-card reveal"><div><h3 class="job-title"><a href="/jobs/${encodeURIComponent(a.job_id)}">${esc(a.title)}</a></h3><div class="job-company">${esc(a.company)}  ${esc(a.location || '')}</div></div><span class="tag">${esc(a.status)}</span></article>`).join('') || '<div class="results-empty">No applications yet. <a href="/jobs">Search for a role</a> and send your first application.</div>'}</div></div>`
    );
  } catch (e) {
    shell(pageError('Applications could not load', e.message));
  }
}
function updateResumePreview() {
  const f = $('#profileForm');
  if (!f) return;
  const val = (n) => esc(f.elements.namedItem(n)?.value || '');
  $('#resumePreview').innerHTML =
    `<h1>${val('name')}</h1><div class="resume-headline">${val('headline')}</div><div class="resume-contact">${val('email')}  ${val('phone')}  ${val('location')}</div><section><h2>Profile</h2><p>${val('bio')}</p></section><section><h2>Skills</h2><p>${val('skills')}</p></section><section><h2>Experience</h2><p>${val('experience')}</p></section><section><h2>Education</h2><p>${val('education')}</p></section>`;
}
async function renderResume() {
  if (!requireRole('candidate')) return;
  try {
    const p = (await api('/profile')).profile;
    shell(
      `${dashboardHeader('Profile & resume', 'Build your candidate profile', '<button class="button button-outline" id="printResume">Print / save as PDF</button>')}<nav class="dashboard-tabs"><a href="/candidate">Applications</a><a class="active" href="/resume">Profile &amp; resume</a></nav><form class="content-card profile-form" id="profileForm"><div class="form-grid"><label class="form-field">Full name<input name="name" required maxlength="120" value="${esc(p.name)}"></label><label class="form-field">Email address<input name="email" value="${esc(p.email)}" disabled></label><label class="form-field">Phone<input name="phone" maxlength="80" value="${esc(p.phone)}"></label><label class="form-field">Professional headline<input name="headline" maxlength="255" placeholder="For example, C++ backend engineer" value="${esc(p.headline)}"></label><label class="form-field full">Location<input name="location" maxlength="255" placeholder="City, country or remote" value="${esc(p.location)}"></label><label class="form-field full">Professional summary<textarea name="bio" rows="4">${esc(p.bio)}</textarea></label><label class="form-field full">Skills <span class="form-help">One skill per line or comma separated</span><textarea name="skills" rows="3">${esc(p.skills)}</textarea></label><label class="form-field full">Work experience <span class="form-help">Use a new paragraph for each position</span><textarea name="experience" rows="6">${esc(p.experience)}</textarea></label><label class="form-field full">Education <span class="form-help">Use a new paragraph for each qualification</span><textarea name="education" rows="4">${esc(p.education)}</textarea></label></div><button class="button button-primary" type="submit">Save profile</button><span id="profileStatus" class="form-help"></span></form><article class="resume-preview" id="resumePreview"></article></div>`
    );
    updateResumePreview();
    $('#profileForm').oninput = updateResumePreview;
    $('#profileForm').onsubmit = async (e) => {
      e.preventDefault();
      const payload = Object.fromEntries(new FormData(e.currentTarget));
      delete payload.email;
      try {
        await api('/profile', { method: 'PUT', body: JSON.stringify(payload) });
        state.user.name = payload.name;
        updateNav();
        $('#profileStatus').textContent = 'Saved successfully.';
        toast('Profile saved.');
      } catch (err) {
        $('#profileStatus').textContent = err.message;
      }
    };
    $('#printResume').onclick = () => window.print();
  } catch (e) {
    shell(pageError('Resume could not load', e.message));
  }
}
function jobFormMarkup(j = {}) {
  return `<form class="job-form" id="jobForm"><div class="form-grid"><label class="form-field full">Job title<input name="title" required minlength="3" value="${esc(j.title || '')}"></label><label class="form-field">Company<input name="company" required value="${esc(j.company || '')}"></label><label class="form-field">Location<input name="location" required placeholder="City, hybrid or remote" value="${esc(j.location || '')}"></label><label class="form-field">Career field<select name="category">${categories.map((c) => `<option ${j.category === c ? 'selected' : ''}>${esc(c)}</option>`).join('')}<option ${!j.category ? 'selected' : ''}>Other</option></select></label><label class="form-field">Job type<select name="job_type">${['Full-time', 'Part-time', 'Contract', 'Internship'].map((c) => `<option ${j.job_type === c ? 'selected' : ''}>${c}</option>`).join('')}</select></label><label class="form-field full">Salary range<input name="salary" placeholder="For example, INR 12-16 LPA" value="${esc(j.salary || '')}"></label><label class="form-field full">Job description<textarea name="description" required minlength="20" rows="7">${esc(j.description || '')}</textarea></label></div><button class="button button-primary" type="submit">${j.id ? 'Save changes' : 'Publish role'}</button></form>`;
}
function openJobEditor(job) {
  const dialog = document.createElement('dialog');
  dialog.className = 'dialog';
  dialog.innerHTML = `<div class="dialog-head"><h2>${job?.id ? 'Edit job' : 'Post a job'}</h2><button class="dialog-close" aria-label="Close">Close</button></div>${jobFormMarkup(job || {})}`;
  document.body.append(dialog);
  dialog.querySelector('.dialog-close').onclick = () => dialog.close();
  dialog.addEventListener('close', () => dialog.remove(), { once: true });
  dialog.showModal();
  dialog.querySelector('#jobForm').onsubmit = async (e) => {
    e.preventDefault();
    const payload = Object.fromEntries(new FormData(e.currentTarget));
    try {
      const method = job?.id ? 'PUT' : 'POST',
        path = job?.id ? `/jobs/${job.id}` : '/jobs';
      await api(path, { method, body: JSON.stringify(payload) });
      dialog.close();
      toast(job?.id ? 'Job updated.' : 'Job published.');
      renderEmployer();
    } catch (err) {
      toast(err.message);
    }
  };
}
async function renderEmployer() {
  if (!requireRole('employer')) return;
  const view = new URLSearchParams(location.search).get('view') || 'jobs';
  if (view === 'applicants') {
    try {
      const d = await api('/applications'),
        apps = d.applications || [];
      shell(
        `${dashboardHeader('Employer centre', 'Applicants', '<button class="button button-primary" id="postJob">Post a role</button>')}<nav class="dashboard-tabs"><a href="/employer">Your jobs</a><a class="active" href="/employer?view=applicants">Applicants</a></nav><div class="job-results">${apps.map((a) => `<article class="job-card"><div class="job-title">${esc(a.candidate)}  ${esc(a.title)}</div><div class="job-company">${esc(a.company)}  ${esc(a.status)}</div><p class="job-summary">${esc(a.cover_letter)}</p><section class="resume-snippet"><b>${esc(a.headline || 'Candidate profile')}</b><p>${esc(a.bio)}</p><p><b>Skills:</b> ${esc(a.skills)}</p><p><b>Experience:</b> ${esc(a.experience)}</p><p><b>Education:</b> ${esc(a.education)}</p></section><label class="form-field status-field">Application status<select data-status="${esc(a.id)}">${['Under review', 'Shortlisted', 'Rejected', 'Hired'].map((s) => `<option ${a.status === s ? 'selected' : ''}>${s}</option>`).join('')}</select></label></article>`).join('') || '<div class="results-empty">No applications yet.</div>'}</div></div>`
      );
      $('#postJob').onclick = () => openJobEditor();
      document.querySelectorAll('[data-status]').forEach(
        (el) =>
          (el.onchange = async () => {
            try {
              await api(`/applications/${el.dataset.status}/status`, {
                method: 'PUT',
                body: JSON.stringify({ status: el.value }),
              });
              toast('Application status updated.');
            } catch (e) {
              toast(e.message);
            }
          })
      );
      return;
    } catch (e) {
      shell(pageError('Applicants could not load', e.message));
      return;
    }
  }
  try {
    const d = await api('/employer/jobs'),
      jobs = d.jobs || [];
    shell(
      `${dashboardHeader('Employer centre', 'Manage your job posts', '<button class="button button-primary" id="postJob">Post a role</button>')}<nav class="dashboard-tabs"><a class="active" href="/employer">Your jobs</a><a href="/employer?view=applicants">Applicants</a></nav><div class="job-results">${jobs.map((j) => `<article class="job-card"><div class="job-card-top"><span class="company-mark">${companyMark(j.company)}</span><div><h3 class="job-title">${esc(j.title)}</h3><div class="job-company">${esc(j.company)}  ${esc(j.location)}</div></div></div><div class="job-card-bottom"><div class="tag-row"><span class="tag">${esc(j.category)}</span><span class="tag">${esc(j.application_count)} applicants</span></div><div class="action-row"><button class="button button-outline button-small" data-edit="${esc(j.id)}">Edit</button><button class="button button-danger button-small" data-delete="${esc(j.id)}">Delete</button></div></div></article>`).join('') || '<div class="results-empty">No roles posted yet. Post your first job to start receiving applications.</div>'}</div></div>`
    );
    $('#postJob').onclick = () => openJobEditor();
    document
      .querySelectorAll('[data-edit]')
      .forEach(
        (b) => (b.onclick = () => openJobEditor(jobs.find((j) => String(j.id) === b.dataset.edit)))
      );
    document.querySelectorAll('[data-delete]').forEach(
      (b) =>
        (b.onclick = async () => {
          if (!confirm('Delete this role and its applications?')) return;
          try {
            await api(`/jobs/${b.dataset.delete}`, { method: 'DELETE' });
            toast('Job deleted.');
            renderEmployer();
          } catch (e) {
            toast(e.message);
          }
        })
    );
  } catch (e) {
    shell(pageError('Employer dashboard could not load', e.message));
  }
}
function renderAuth(register) {
  if (state.user) {
    const home =
      state.user.role === 'candidate'
        ? '/candidate'
        : state.user.role === 'employer'
          ? '/employer'
          : '/admin';
    shell(
      `<div class="auth-wrap"><section class="auth-card"><h2>You are already signed in</h2><p>Continue to your account or sign out before switching accounts.</p><a class="button button-primary" href="${home}">Open dashboard</a> <button class="button button-outline" id="authSignout">Sign out</button></section></div>`
    );
    $('#authSignout').onclick = async () => {
      try {
        await api('/auth/logout', { method: 'POST' });
      } catch {}
      clearSession();
    };
    return;
  }
  const params = new URLSearchParams(location.search),
    next = params.get('next') || '',
    requestedRole = params.get('role') === 'employer' ? 'employer' : 'candidate';
  shell(
    `<div class="auth-wrap"><section class="auth-promo"><div class="eyebrow">${register ? 'Join Launchboard' : 'Welcome back'}</div><h1>${register ? 'Take the next step in your career.' : 'Pick up where your search left off.'}</h1><p>${register ? 'Create a candidate profile, apply to sample roles, or join as an employer and post a vacancy.' : 'Sign in to review applications, update your profile, or manage your hiring.'}</p><div class="auth-benefits"><span>1. Search roles across 11 career fields</span><span>2. Keep applications and profile details together</span><span>3. Employers can publish and manage open positions</span></div></section><section class="auth-card"><h2>${register ? 'Create your account' : 'Sign in'}</h2><p>${register ? 'Choose how you want to use Launchboard.' : 'Use the email and password from your account.'}</p><form id="authForm"><div class="form-field ${register ? '' : 'hidden'}" id="nameWrap">Full name<input name="name" id="authName" autocomplete="name" ${register ? 'required minlength="2" maxlength="120"' : ''}></div>${register ? '<label class="form-field">I want to<select name="role"><option value="candidate">Find a job</option><option value="employer">Hire candidates</option></select></label>' : ''}<label class="form-field">Email address<input type="email" name="email" required maxlength="254" autocomplete="email" placeholder="you@example.com"></label><label class="form-field">Password<input type="password" name="password" required minlength="10" maxlength="200" autocomplete="${register ? 'new-password' : 'current-password'}" placeholder="At least 10 characters"></label><div class="auth-error" id="authError" role="alert"></div><button class="button button-primary" type="submit">${register ? 'Create account' : 'Sign in'}</button></form><div class="auth-switch">${register ? 'Already have an account?' : 'New to Launchboard?'} <a href="/${register ? 'login' : 'signup'}">${register ? 'Sign in' : 'Create an account'}</a></div></section></div>`
  );
  const roleSelect = $('#authForm select[name="role"]');
  if (roleSelect) roleSelect.value = requestedRole;
  $('#authForm').onsubmit = async (e) => {
    e.preventDefault();
    const payload = Object.fromEntries(new FormData(e.currentTarget)),
      error = $('#authError'),
      button = e.currentTarget.querySelector('button[type=submit]');
    button.disabled = true;
    button.textContent = register ? 'Creating account...' : 'Signing in...';
    error.classList.remove('visible');
    try {
      const d = await api(register ? '/auth/register' : '/auth/login', {
        method: 'POST',
        body: JSON.stringify(payload),
      });
      state.token = d.token;
      state.user = d.user;
      sessionStorage.setItem('lb_token', d.token);
      updateNav();
      const fallback =
          register && state.user.role === 'candidate'
            ? '/resume'
            : state.user.role === 'employer'
              ? '/employer'
              : state.user.role === 'admin'
                ? '/admin'
                : '/candidate',
        required = next.startsWith('/employer')
          ? 'employer'
          : next.startsWith('/candidate') || next.startsWith('/resume')
            ? 'candidate'
            : '';
      const safeNext =
        next.startsWith('/') &&
        !next.startsWith('//') &&
        (!required || required === state.user.role);
      location.href = safeNext ? next : fallback;
    } catch (err) {
      error.textContent = err.message;
      error.classList.add('visible');
      button.disabled = false;
      button.textContent = register ? 'Create account' : 'Sign in';
    }
  };
}
async function renderAdmin() {
  if (!state.user || state.user.role !== 'admin') {
    shell(
      '<div class="page-container"><div class="notice">Admin access required. <a href="/">Return home</a>.</div></div>'
    );
    return;
  }
  try {
    const d = await api('/admin/stats');
    shell(
      `${dashboardHeader('Administration', 'Portal overview', '')}<div class="category-grid admin-stats"><article class="content-card stat-card"><span>Registered users</span><strong>${esc(d.users)}</strong></article><article class="content-card stat-card"><span>Roles</span><strong>${esc(d.jobs)}</strong></article><article class="content-card stat-card"><span>Applications</span><strong>${esc(d.applications)}</strong></article></div></div>`
    );
  } catch (e) {
    shell(pageError('Admin dashboard could not load', e.message));
  }
}
function renderNotFound() {
  shell(
    '<div class="page-container"><div class="page-error"><h1>That page is not here</h1><p>Use one of the portal sections below to continue.</p><a class="button button-primary" href="/jobs">Browse jobs</a> <a class="button button-outline" href="/">Home</a></div></div>'
  );
}
async function render() {
  activeNav();
  updateNav();
  const path = location.pathname;
  if (path === '/') return renderHome();
  if (path === '/admin') return renderAdmin();
  if (path === '/jobs') return renderJobs();
  if (/^\/jobs\/\d+$/.test(path)) return renderJobDetail(path.split('/')[2]);
  if (path === '/candidate') return renderCandidate();
  if (path === '/employer') return renderEmployer();
  if (path === '/resume') return renderResume();
  if (path === '/login') return renderAuth(false);
  if (path === '/signup') return renderAuth(true);
  return renderNotFound();
}
$('#mobileNavToggle').onclick = () => {
  const nav = $('.primary-nav'),
    open = nav.classList.toggle('open');
  $('#mobileNavToggle').setAttribute('aria-expanded', String(open));
};
(async () => {
  if (state.token) {
    try {
      state.user = (await api('/auth/me')).user;
    } catch {
      state.token = '';
      sessionStorage.removeItem('lb_token');
    }
  }
  await render();
})();
