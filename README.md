# Launchboard job portal

Responsive job portal using a vanilla HTML/CSS/JavaScript frontend, a C++17/Crow REST API, and MySQL
8 through ODBC. C++ owns authentication, validation, authorization, job and application workflows,
profile/resume persistence, and database access.

For complete Windows installation and first-run instructions, follow
[SETUP_GUIDE.md](SETUP_GUIDE.md).

On the configured development machine, [Start Launchboard.bat](<Start Launchboard.bat>) starts the
local server and opens the site. The local database credential is stored encrypted for that machine
and is excluded from Git.

## Features

- Candidate and employer signup/login with salted PBKDF2 password hashes
- Separate job search, job detail, sign-in/sign-up, candidate dashboard, resume, and employer
  dashboard pages
- Search published roles by keyword, location, type, and career field
- Sixteen repeat-safe sample jobs across software, healthcare, finance, marketing, engineering,
  education, HR, design, logistics, and customer service are added to an empty or existing MySQL
  database at startup
- Candidate profile editor with headline, contact information, summary, skills, experience, and
  education
- Resume builder saves to MySQL; use **Print / save as PDF** and choose Save as PDF in the browser
  print dialog
- Apply to jobs with a cover letter and track application status
- Employer job posting, editing, deletion, applicant review, and status updates
- Admin statistics endpoint (promote an account to `admin` manually; no default admin password is
  shipped)

## Windows local setup (MySQL)

1. Install a C++17 compiler, CMake 3.20+, and **MySQL Connector/ODBC 8.0**. CMake fetches Crow,
   standalone Asio, and nlohmann/json on the first configure. Linux/macOS builds also require
   OpenSSL development files; Windows uses the built-in BCrypt API. The ODBC driver name in the
   connection string must match the name installed on your machine (commonly
   `MySQL ODBC 8.0 Unicode Driver`).
2. In MySQL Workbench or the MySQL shell, create a database and account. For example:

   ```sql
   CREATE DATABASE launchboard CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
   CREATE USER 'launchboard'@'localhost' IDENTIFIED BY 'choose-a-local-password';
   GRANT ALL PRIVILEGES ON launchboard.* TO 'launchboard'@'localhost';
   ```

3. Open PowerShell in this folder and set the connection string for this terminal (replace the
   password and driver name as needed):

   ```powershell
   $env:DATABASE_DRIVER = 'mysql'
   $env:DATABASE_CONNECTION = 'DRIVER={MySQL ODBC 8.0 Unicode Driver};SERVER=localhost;PORT=3306;DATABASE=launchboard;USER=launchboard;PASSWORD=choose-a-local-password;OPTION=3;'
   ```

   `.env.example` is a reference only; the executable reads process environment variables and does
   not parse `.env` files.

4. Open a Visual Studio Developer PowerShell (or a shell with the MSVC compiler and Ninja on `PATH`)
   and configure/build. CMake downloads Crow, standalone Asio, and nlohmann/json during the first
   configure, so network access is needed once:

   ```powershell
   cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build-ninja
   .\build-ninja\launchboard.exe
   ```

   Open [http://localhost:8080](http://localhost:8080). Tables and sample listings are created
   automatically; startup also adds profile and job category columns to an existing MySQL database.
   Registration errors now include the server's database diagnostic in the form so connection or
   schema problems are visible.

## API overview

Authenticated routes use `Authorization: Bearer <token>`.

| Method          | Route                                   | Purpose                                       |
| --------------- | --------------------------------------- | --------------------------------------------- |
| GET             | `/api/health`                           | Server and database health                    |
| POST            | `/api/auth/register`, `/api/auth/login` | Candidate/employer accounts and sign-in       |
| GET             | `/api/auth/me`                          | Current session account                       |
| GET/PUT         | `/api/profile`                          | Read and save candidate profile/resume fields |
| GET             | `/api/jobs`, `/api/jobs/:id`            | Search and view published roles               |
| POST/PUT/DELETE | `/api/jobs`, `/api/jobs/:id`            | Employer job management                       |
| POST            | `/api/jobs/:id/apply`                   | Candidate application                         |
| GET             | `/api/applications`                     | Candidate's or employer's applications        |
| PUT             | `/api/applications/:id/status`          | Employer application status management        |
| GET             | `/api/admin/stats`                      | Admin counts                                  |

## Pages

The frontend uses separate browser routes: `/` home, `/jobs` search, `/jobs/:id` detail, `/signup`,
`/login`, `/candidate` applications, `/resume`, `/employer`, and `/admin`.

To grant admin access locally, register an account first, then update its role in MySQL:

```sql
UPDATE users SET role = 'admin' WHERE email = 'you@example.com';
```

Log out and back in for the role change to take effect.

## Notes

- The API uses prepared ODBC statements. MySQL is the supported database for profile and resume
  persistence. `DATABASE_DRIVER=access` is not supported by the latest profile schema migration; use
  MySQL.
- Bearer tokens live in process memory and expire after 12 hours. Browser storage uses
  `sessionStorage`; restarting the server signs users out. Use HTTPS and persistent sessions before
  any public deployment.
- This project is a local development app. Keep database credentials private and do not expose the
  development server directly to the public internet.
