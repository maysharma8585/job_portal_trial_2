# Launchboard setup guide for Windows

This guide starts with a new Windows setup and walks through installing the database and C++ tools,
connecting the project to MySQL, starting the portal, and trying the main features. You do not need
to create the portal's tables yourself; Launchboard creates them and inserts sample jobs when it
starts successfully.

## What you will install

1. MySQL Server, which stores accounts, jobs, profiles, and applications.
2. MySQL Workbench, a visual tool for running SQL commands.
3. MySQL Connector/ODBC, which lets this C++ project connect to MySQL.
4. Visual Studio C++ build tools and CMake, which compile the C++ server.

## 1. Install MySQL Server, Workbench, and Connector/ODBC

1. Open the official
   [MySQL Installer for Windows download page](https://dev.mysql.com/downloads/installer/).
2. Download the **mysql-installer-community** full installer if you want the installer to have the
   packages available locally. The smaller **mysql-installer-web-community** installer downloads
   packages while it runs. Both are official installers.
3. Run the downloaded `.msi`. Approve the Windows prompt if it asks for administrator permission.
4. In the setup type screen, choose **Custom** so you can explicitly select the required products.
   In the product selection screen, add:
   - **MySQL Server 8.0** (the project is compatible with MySQL 8.x).
   - **MySQL Workbench**.
   - **MySQL Connector/ODBC 8.0**, including the 64-bit Unicode driver.
5. Click **Next** and let the installer download/install the selected products. If a product is not
   listed, use the Installer's product catalog to add it. Alternatively, download Connector/ODBC
   from the [official Connector/ODBC page](https://dev.mysql.com/downloads/connector/odbc/) and run
   its Windows installer.
6. When configuration starts, use the defaults for a local development server:
   - Config type: **Development Computer**.
   - Connectivity: TCP/IP enabled, port **3306**.
   - Authentication: use the recommended strong password authentication option.
   - Windows Service: install it as a service and enable start at system startup.
   - Accounts: set a password for the MySQL `root` account and write it down somewhere private. Do
     not put the root password in project files.
7. Finish the configuration wizard. If it offers **Check** or **Test Connection**, use it to confirm
   the server starts. Keep MySQL Workbench installed; the next section uses it to create the app's
   database and a restricted app account.

MySQL's official
[Windows installation guide](https://dev.mysql.com/doc/refman/8.4/en/windows-installation.html)
describes the MSI/configurator flow. The project needs Connector/ODBC because its C++ database layer
uses Windows ODBC; see the
[official Connector/ODBC guide](https://dev.mysql.com/doc/connector-odbc/en/).

## 2. Create the project database and its user

1. Open **MySQL Workbench** from the Windows Start menu.
2. Open the local connection created by the installer (often named **Local instance MySQL80**). If
   prompted, enter the root password you chose above.
3. In Workbench, choose **File → New Query Tab** (or press `Ctrl+T`).
4. Paste the following SQL into the query tab. Replace `Choose_A_Strong_Local_Password_123!` with a
   new password you choose for this app, then click the lightning-bolt **Execute** button:

   ```sql
   CREATE DATABASE IF NOT EXISTS launchboard CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
   CREATE USER 'launchboard'@'127.0.0.1' IDENTIFIED BY 'Choose_A_Strong_Local_Password_123!';
   GRANT ALL PRIVILEGES ON launchboard.* TO 'launchboard'@'127.0.0.1';
   ```

5. If you already created this database or user, Workbench may report that it already exists. In
   that case, do not rerun the `CREATE` lines. You can change the app user's password with:

   ```sql
   ALTER USER 'launchboard'@'127.0.0.1' IDENTIFIED BY 'Choose_A_Strong_Local_Password_123!';
   ```

   Keep the password consistent with the one you will set in the next section. The account needs
   permission to create and alter tables in the `launchboard` database; the `GRANT` above provides
   that for this local project.

## 3. Confirm the ODBC driver name

The connection string must name the installed ODBC driver exactly.

1. Open the Windows Start menu and search for **ODBC Data Sources (64-bit)**. Open it.
2. Select the **Drivers** tab.
3. Find the MySQL Unicode driver. With the 8.0 driver it is commonly named **MySQL ODBC 8.0 Unicode
   Driver**. Copy its name exactly, including spaces and version.
4. If there is no MySQL Unicode driver in this list, Connector/ODBC is not installed. Install it
   using step 1 and reopen ODBC Data Sources.

Use the 64-bit ODBC administrator because this project is built as a 64-bit executable.

## 4. Install the C++ build tools

If you already have Visual Studio with C++ desktop development tools, CMake, and Ninja, you can skip
to step 5.

1. Download and install [Visual Studio Community](https://visualstudio.microsoft.com/vs/community/)
   (or Visual Studio Build Tools if you do not need the IDE).
2. In Visual Studio Installer, select the workload named **Desktop development with C++**.
3. In the workload's individual components, make sure these are selected:
   - MSVC C++ x64/x86 build tools.
   - A Windows 10 or Windows 11 SDK.
   - C++ CMake tools for Windows.
   - CMake and Ninja (if shown as separate components).
4. Click **Install** or **Modify** and wait for setup to complete.

On the first CMake configure, CMake downloads Crow, Asio, and nlohmann/json from their public
repositories. Keep internet access available during that first build. The project's frontend is
plain HTML, CSS, and JavaScript; it does not need a separate Node/npm install.

## 5. Configure and build Launchboard

1. Open the project folder in File Explorer:

   `C:\Users\expec\OneDrive\Desktop\job portal`

2. Open **Developer PowerShell for Visual Studio** from the Start menu. This provides the C++
   compiler environment needed by CMake.
3. Change PowerShell to the project folder (quotes matter because the folder name contains a space):

   ```powershell
   Set-Location 'C:\Users\expec\OneDrive\Desktop\job portal'
   ```

   If you put the project in another folder, use that folder path instead.

4. Configure a Release build:

   ```powershell
   cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
   ```

   On the first run, wait for CMake to download the C++ libraries. If it says Ninja is missing, use
   Visual Studio Installer to add CMake/Ninja tools, close Developer PowerShell, reopen it, and
   retry.

5. Compile the app:

   ```powershell
   cmake --build build-ninja
   ```

6. Confirm the executable exists at:

   `C:\Users\expec\OneDrive\Desktop\job portal\build-ninja\launchboard.exe`

## 6. Configure the MySQL connection and start the server

Set the settings in the same PowerShell window where you will start the app. Replace the password
with the app user's password from step 2. Replace the driver name if step 3 showed a different name.

```powershell
$env:DATABASE_DRIVER = 'mysql'
$env:DATABASE_CONNECTION = 'DRIVER={MySQL ODBC 8.0 Unicode Driver};SERVER=127.0.0.1;PORT=3306;DATABASE=launchboard;USER=launchboard;PASSWORD=Choose_A_Strong_Local_Password_123!;OPTION=3;'
$env:PORT = '8080'
```

Now start the server:

```powershell
& '.\build-ninja\launchboard.exe'
```

Keep this PowerShell window open while using the portal. When startup succeeds, the program stays
running and serves the website/API. On startup it creates/updates the tables and inserts the sample
listings. You should see 16 sample jobs across the included fields when the site opens. **Do not
close this window while testing.** To stop the server, focus this window and press `Ctrl+C`.

These environment variables last only for this PowerShell window. If you open a new one later,
repeat the three `$env:` commands before launching the app. Do not save your real database password
in `.env.example`, source code, or a file you plan to share.

## 7. Open and test the site

1. With the server still running, open a browser and visit
   [http://localhost:8080](http://localhost:8080).
2. The home page should load with the `#cffae3` background and sample roles.
3. Click **Find jobs**, try a keyword, location, career field, and job type, then open a result to
   see its detail page.
4. Create a **candidate** account using **Create account**. Use an email address you have not used
   before and a password at least 10 characters long.
5. After signup, the app opens the profile/resume page. Add profile details and save them. Use
   **Print / save as PDF** if you want a resume file.
6. Open a job and choose **Apply for this job**. Enter a note of at least 20 characters and submit
   it.
7. Open **My applications** from the header to see the submitted application. Its job title opens
   the job detail page.
8. To test employer features, sign out, create another account, and choose **Hire candidates**
   during signup. Open **Employer dashboard**, post a role, edit it, review applicants, and change
   an application status. The employer dashboard only manages jobs owned by that employer.
9. The optional admin dashboard requires manually promoting an account; see the Admin section below.

## 8. Useful page URLs

- Home: `http://localhost:8080/`
- Search jobs: `http://localhost:8080/jobs`
- Job detail: click a job, or use `http://localhost:8080/jobs/1` for ID 1 if it exists
- Sign up: `http://localhost:8080/signup`
- Sign in: `http://localhost:8080/login`
- Candidate applications: `http://localhost:8080/candidate`
- Profile and resume: `http://localhost:8080/resume`
- Employer dashboard: `http://localhost:8080/employer`
- Employer applicants: `http://localhost:8080/employer?view=applicants`
- Admin dashboard: `http://localhost:8080/admin`
- Health check: `http://localhost:8080/api/health`

## 9. Optional: enable the admin dashboard

The project intentionally does not ship with a default admin account/password. To promote an account
locally:

1. Register an account and sign in once so the user record is created.
2. In Workbench, open a query tab and run this SQL, replacing the email:

   ```sql
   UPDATE launchboard.users SET role = 'admin' WHERE email = 'you@example.com';
   ```

3. Sign out of Launchboard and sign in again. Open `/admin`.

## 10. Troubleshooting

### “Account creation failed” or “Could not reach the server”

- **Could not reach the server**: check that the server PowerShell window is still running and visit
  `http://localhost:8080` again.
- **Account creation failed: ...**: read the detailed message shown in the form and in the server
  PowerShell window. Common causes are a stopped MySQL service, wrong app password, database/user
  not created, missing ODBC driver, or driver name mismatch.
- Make sure the MySQL Windows service is running. Open Start, search **Services**, find the MySQL
  service (often `MySQL80`), and choose **Start** if it is stopped.
- Verify that `DATABASE_CONNECTION` uses your real password and the exact ODBC driver name from
  step 3.
- Confirm the app user has privileges on `launchboard` and that port `3306` matches the MySQL server
  configuration.

### “Data source name not found” or the message says the driver is missing

Install the 64-bit MySQL Connector/ODBC Unicode driver. Open **ODBC Data Sources (64-bit) →
Drivers** and copy the driver name exactly into `DRIVER={...}` in the connection string.

### The page is unstyled or stays on “Loading Launchboard...” in VS Code Live Server

Open `public/index.html` with Live Server so the stylesheet and script load from `/public/`. For
API-backed search, sign-in, applications, and profile features, the C++ server must also be running
on port `8080`; the frontend automatically sends API requests there when Live Server uses port
`5500`. Live Server by itself only serves the frontend files.

### CMake cannot find a compiler, Ninja, or Windows SDK

Install the missing component in Visual Studio Installer under **Desktop development with C++**,
then reopen **Developer PowerShell for Visual Studio** and rerun the CMake configure/build commands.

### Port 8080 is already in use

In the same PowerShell window, set another port before launching:

```powershell
$env:PORT = '8081'
& '.\build-ninja\launchboard.exe'
```

Then open `http://localhost:8081`.

### I changed source files and need to rebuild

Stop the running app with `Ctrl+C`, open Developer PowerShell in the project directory, and run:

```powershell
cmake --build build-ninja
```

Then start it again with the database environment variables set as described in step 6.

## Notes

- The app is intended for local development and testing. Do not expose it publicly as-is.
- Sample jobs are created once and are not duplicated on every startup.
- The session is held in server memory and expires after 12 hours; restarting the app signs users
  out.
- Keep the database password private. `.env.example` contains only a placeholder and is not
  automatically loaded by the executable.
