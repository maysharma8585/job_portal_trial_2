#include "crow.h"
#include <sql.h>
#include <sqlext.h>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <stdexcept>
#include <vector>

namespace {
using Json = crow::json::wvalue;
struct Row {
  std::map<std::string, std::string> v;
  std::string operator[](const std::string &k) const {
    auto i = v.find(k);
    return i == v.end() ? "" : i->second;
  }
};

std::string env(const char *key, const char *fallback = "") {
  const char *p = std::getenv(key);
  return p ? p : fallback;
}
std::string hex(const unsigned char *p, size_t n) {
  std::ostringstream o;
  o << std::hex << std::setfill('0');
  for (size_t i = 0; i < n; i++)
    o << std::setw(2) << static_cast<int>(p[i]);
  return o.str();
}
std::string randomHex(size_t n = 32) {
  std::vector<unsigned char> b(n);
#ifdef _WIN32
  if (BCryptGenRandom(nullptr, b.data(), static_cast<ULONG>(n), BCRYPT_USE_SYSTEM_PREFERRED_RNG) <
      0)
    throw std::runtime_error("secure random generator failed");
#else
  if (RAND_bytes(b.data(), static_cast<int>(n)) != 1)
    throw std::runtime_error("secure random generator failed");
#endif
  return hex(b.data(), n);
}
std::string passwordHash(const std::string &pw, const std::string &salt) {
  unsigned char out[32];
#ifdef _WIN32
  BCRYPT_ALG_HANDLE algorithm = nullptr;
  if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr,
                                  BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
    throw std::runtime_error("password hashing initialization failed");
  auto status = BCryptDeriveKeyPBKDF2(
      algorithm, reinterpret_cast<PUCHAR>(const_cast<char *>(pw.data())),
      static_cast<ULONG>(pw.size()), reinterpret_cast<PUCHAR>(const_cast<char *>(salt.data())),
      static_cast<ULONG>(salt.size()), 210000, out, sizeof(out), 0);
  BCryptCloseAlgorithmProvider(algorithm, 0);
  if (status < 0)
    throw std::runtime_error("password hashing failed");
#else
  if (PKCS5_PBKDF2_HMAC(pw.c_str(), static_cast<int>(pw.size()),
                        reinterpret_cast<const unsigned char *>(salt.data()),
                        static_cast<int>(salt.size()), 210000, EVP_sha256(), sizeof(out), out) != 1)
    throw std::runtime_error("password hashing failed");
#endif
  return hex(out, sizeof(out));
}
std::string trimLower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

class Database {
  SQLHENV env_ = SQL_NULL_HENV;
  SQLHDBC dbc_ = SQL_NULL_HDBC;
  bool access_ = false;
  std::mutex mutex_;
  void check(SQLRETURN rc, SQLSMALLINT type, SQLHANDLE h, const char *what) {
    if (SQL_SUCCEEDED(rc))
      return;
    SQLCHAR state[6], msg[512];
    SQLINTEGER native;
    SQLSMALLINT len;
    SQLGetDiagRecA(type, h, 1, state, &native, msg, sizeof(msg), &len);
    throw std::runtime_error(std::string(what) + ": " + reinterpret_cast<char *>(msg));
  }
  SQLHSTMT statement(const std::string &sql, const std::vector<std::string> &args) {
    SQLHSTMT s;
    check(SQLAllocHandle(SQL_HANDLE_STMT, dbc_, &s), SQL_HANDLE_DBC, dbc_, "allocate statement");
    auto rc = SQLPrepareA(s, reinterpret_cast<SQLCHAR *>(const_cast<char *>(sql.c_str())), SQL_NTS);
    if (!SQL_SUCCEEDED(rc)) {
      try {
        check(rc, SQL_HANDLE_STMT, s, "prepare SQL");
      } catch (...) {
        SQLFreeHandle(SQL_HANDLE_STMT, s);
        throw;
      }
    }
    std::vector<SQLLEN> lengths(args.size());
    for (size_t i = 0; i < args.size(); ++i) {
      lengths[i] = static_cast<SQLLEN>(args[i].size());
      rc = SQLBindParameter(s, static_cast<SQLUSMALLINT>(i + 1), SQL_PARAM_INPUT, SQL_C_CHAR,
                            SQL_VARCHAR, std::max<size_t>(args[i].size(), 1), 0,
                            const_cast<char *>(args[i].c_str()),
                            static_cast<SQLLEN>(args[i].size() + 1), &lengths[i]);
      if (!SQL_SUCCEEDED(rc)) {
        SQLFreeHandle(SQL_HANDLE_STMT, s);
        check(rc, SQL_HANDLE_STMT, s, "bind SQL parameter");
      }
    }
    rc = SQLExecute(s);
    if (!SQL_SUCCEEDED(rc)) {
      try {
        check(rc, SQL_HANDLE_STMT, s, "execute SQL");
      } catch (...) {
        SQLFreeHandle(SQL_HANDLE_STMT, s);
        throw;
      }
    }
    return s;
  }

  // database - mysql

public:
  Database() {
    access_ = trimLower(env("DATABASE_DRIVER", "mysql")) == "access";
    check(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env_), SQL_HANDLE_ENV, env_,
          "allocate ODBC environment");
    check(SQLSetEnvAttr(env_, SQL_ATTR_ODBC_VERSION, reinterpret_cast<SQLPOINTER>(SQL_OV_ODBC3), 0),
          SQL_HANDLE_ENV, env_, "set ODBC version");
    check(SQLAllocHandle(SQL_HANDLE_DBC, env_, &dbc_), SQL_HANDLE_ENV, env_,
          "allocate ODBC connection");
    auto cs = env("DATABASE_CONNECTION");
    if (cs.empty())
      throw std::runtime_error("DATABASE_CONNECTION is required; see .env.example");
    SQLCHAR out[1024];
    SQLSMALLINT n;
    auto rc = SQLDriverConnectA(dbc_, nullptr, reinterpret_cast<SQLCHAR *>(cs.data()), SQL_NTS, out,
                                sizeof(out), &n, SQL_DRIVER_NOPROMPT);
    check(rc, SQL_HANDLE_DBC, dbc_, "connect database");
    initialize();
  }
  ~Database() {
    if (dbc_ != SQL_NULL_HDBC) {
      SQLDisconnect(dbc_);
      SQLFreeHandle(SQL_HANDLE_DBC, dbc_);
    }
    if (env_ != SQL_NULL_HENV)
      SQLFreeHandle(SQL_HANDLE_ENV, env_);
  }
  void initialize() {
    const std::string id = access_ ? "COUNTER PRIMARY KEY" : "INT AUTO_INCREMENT PRIMARY KEY";
    const std::string text = access_ ? "TEXT(255)" : "VARCHAR(255)";
    auto ddl = [&](const std::string &q) {
      SQLHSTMT s;
      SQLAllocHandle(SQL_HANDLE_STMT, dbc_, &s);
      auto rc =
          SQLExecDirectA(s, reinterpret_cast<SQLCHAR *>(const_cast<char *>(q.c_str())), SQL_NTS);
      if (!SQL_SUCCEEDED(rc)) {
        SQLCHAR state[6] = {};
        SQLGetDiagRecA(SQL_HANDLE_STMT, s, 1, state, nullptr, nullptr, 0, nullptr);
        if (std::string(reinterpret_cast<char *>(state)) != "42S01") {
          try {
            check(rc, SQL_HANDLE_STMT, s, "create database table");
          } catch (...) {
            SQLFreeHandle(SQL_HANDLE_STMT, s);
            throw;
          }
        }
      }
      SQLFreeHandle(SQL_HANDLE_STMT, s);
    };
    ddl("CREATE TABLE users (id " + id + ", name " + text + " NOT NULL, email " + text +
        " NOT NULL, password_hash " + text + " NOT NULL, salt " + text + " NOT NULL, role " + text +
        " NOT NULL)");
    ddl("CREATE TABLE jobs (id " + id + ", employer_id INT NOT NULL, title " + text +
        " NOT NULL, company " + text + " NOT NULL, location " + text + " NOT NULL, job_type " +
        text + " NOT NULL, category " + text + " NOT NULL DEFAULT 'Other', salary " + text +
        " NOT NULL, description TEXT NOT NULL, status " + text + " NOT NULL)");
    ddl("CREATE TABLE applications (id " + id +
        ", job_id INT NOT NULL, candidate_id INT NOT NULL, cover_letter TEXT NOT NULL, status " +
        text + " NOT NULL)");
    // Lightweight additive migrations keep existing local databases usable.
    auto addColumn = [&](const std::string &q) {
      SQLHSTMT s;
      SQLAllocHandle(SQL_HANDLE_STMT, dbc_, &s);
      auto rc =
          SQLExecDirectA(s, reinterpret_cast<SQLCHAR *>(const_cast<char *>(q.c_str())), SQL_NTS);
      if (!SQL_SUCCEEDED(rc)) {
        SQLCHAR state[6] = {};
        SQLGetDiagRecA(SQL_HANDLE_STMT, s, 1, state, nullptr, nullptr, 0, nullptr);
        std::string st(reinterpret_cast<char *>(state));
        if (st != "42S21" && st != "42S22") {
          try {
            check(rc, SQL_HANDLE_STMT, s, "update database schema");
          } catch (...) {
            SQLFreeHandle(SQL_HANDLE_STMT, s);
            throw;
          }
        }
      }
      SQLFreeHandle(SQL_HANDLE_STMT, s);
    };
    if (!access_) {
      addColumn("ALTER TABLE users ADD COLUMN phone VARCHAR(80) NOT NULL DEFAULT ''");
      addColumn("ALTER TABLE users ADD COLUMN headline VARCHAR(255) NOT NULL DEFAULT ''");
      addColumn("ALTER TABLE users ADD COLUMN location VARCHAR(255) NOT NULL DEFAULT ''");
      addColumn("ALTER TABLE users ADD COLUMN bio TEXT NULL");
      addColumn("ALTER TABLE users ADD COLUMN skills TEXT NULL");
      addColumn("ALTER TABLE users ADD COLUMN experience TEXT NULL");
      addColumn("ALTER TABLE users ADD COLUMN education TEXT NULL");
      addColumn("ALTER TABLE jobs ADD COLUMN category VARCHAR(120) NOT NULL DEFAULT 'Other'");
      seedJobs();
    }
  }
  void seedJobs() {
    const std::string company = "Launchboard Sample Employers";
    auto employers =
        query("SELECT id FROM users WHERE email=?", {"sample-employer@launchboard.local"});
    std::string employerId;
    if (employers.empty()) {
      auto seedSalt = randomHex(16);
      employerId =
          executeInsert("INSERT INTO users (name,email,password_hash,salt,role) VALUES (?,?,?,?,?)",
                        {"Launchboard Sample Employers", "sample-employer@launchboard.local",
                         passwordHash(randomHex(32), seedSalt), seedSalt, "employer"});
    } else
      employerId = employers.front()["id"];
    struct Sample {
      const char *title;
      const char *category;
      const char *location;
      const char *type;
      const char *salary;
      const char *description;
    };
    const Sample samples[] = {
        {"C++ Backend Engineer", "Software & IT", "Bengaluru, Hybrid", "Full-time", "INR 18-26 LPA",
         "Build reliable C++ services and APIs. Work with SQL, profiling tools, code reviews, and "
         "a small product team."},
        {"Frontend Developer", "Software & IT", "Remote, India", "Full-time", "INR 12-18 LPA",
         "Create accessible interfaces with JavaScript, CSS, and thoughtful interaction design. "
         "Partner with product and backend engineers."},
        {"Registered Nurse", "Healthcare", "Mumbai, On-site", "Full-time", "INR 6-9 LPA",
         "Coordinate patient care, maintain clear clinical records, and work with a collaborative "
         "ward team across rotating shifts."},
        {"Clinical Operations Coordinator", "Healthcare", "Pune, Hybrid", "Full-time",
         "INR 7-10 LPA",
         "Support clinic scheduling, patient communication, and quality improvement projects "
         "across a growing care network."},
        {"Financial Analyst", "Finance & Accounting", "Gurugram, Hybrid", "Full-time",
         "INR 10-15 LPA",
         "Prepare forecasts, explain monthly performance, and help business partners make informed "
         "investment decisions."},
        {"Accounts Payable Specialist", "Finance & Accounting", "Chennai, On-site", "Full-time",
         "INR 5-8 LPA",
         "Manage vendor invoices, reconcile statements, and improve month-end processes with the "
         "finance operations team."},
        {"Digital Marketing Manager", "Marketing", "Remote, India", "Full-time", "INR 12-17 LPA",
         "Plan measurable campaigns across search, social, and lifecycle channels. Own "
         "experiments, reporting, and agency coordination."},
        {"Content Marketing Associate", "Marketing & Communications", "Delhi, Hybrid", "Full-time",
         "INR 7-10 LPA",
         "Research customer needs and produce useful articles, newsletters, and campaign content "
         "with subject matter experts."},
        {"Mechanical Design Engineer", "Engineering & Manufacturing", "Ahmedabad, On-site",
         "Full-time", "INR 9-14 LPA",
         "Develop production-ready mechanical designs, review prototypes, and collaborate with "
         "manufacturing and quality teams."},
        {"Civil Site Engineer", "Engineering & Manufacturing", "Hyderabad, On-site", "Contract",
         "INR 8-12 LPA",
         "Coordinate site activities, review drawings, and track safety, quality, and delivery "
         "milestones with contractors."},
        {"Secondary School Science Teacher", "Education", "Jaipur, On-site", "Full-time",
         "INR 5-8 LPA",
         "Plan engaging science lessons, assess student progress, and work with colleagues to "
         "support different learning needs."},
        {"Learning Experience Designer", "Education", "Remote, India", "Contract", "INR 9-13 LPA",
         "Turn complex material into clear online learning experiences with instructors, writers, "
         "and multimedia designers."},
        {"People Operations Partner", "Human Resources", "Bengaluru, Hybrid", "Full-time",
         "INR 12-18 LPA",
         "Support managers through hiring, onboarding, employee relations, and practical "
         "improvements to people processes."},
        {"UX Product Designer", "Design & Product", "Mumbai, Hybrid", "Full-time", "INR 14-20 LPA",
         "Research user needs, map workflows, and prototype clear product experiences with "
         "engineers and product managers."},
        {"Supply Chain Planner", "Logistics & Operations", "Pune, On-site", "Full-time",
         "INR 8-12 LPA",
         "Balance demand and inventory, coordinate suppliers, and make delivery performance "
         "visible through useful reporting."},
        {"Customer Support Specialist", "Customer Service", "Remote, India", "Full-time",
         "INR 5-7 LPA",
         "Help customers resolve product questions with care, document recurring issues, and share "
         "feedback with product teams."}};
    for (const auto &job : samples)
      if (query("SELECT id FROM jobs WHERE title=? AND company=?", {job.title, company}).empty())
        execute("INSERT INTO jobs "
                "(employer_id,title,company,location,job_type,category,salary,description,status) "
                "VALUES (?,?,?,?,?,?,?,?,'published')",
                {employerId, job.title, company, job.location, job.type, job.category, job.salary,
                 job.description});
  }
  std::vector<Row> query(const std::string &sql, const std::vector<std::string> &args = {}) {
    std::lock_guard<std::mutex> l(mutex_);
    auto s = statement(sql, args);
    std::vector<Row> rows;
    SQLSMALLINT n = 0;
    SQLNumResultCols(s, &n);
    while (SQLFetch(s) == SQL_SUCCESS) {
      Row r;
      for (SQLSMALLINT i = 1; i <= n; i++) {
        SQLCHAR name[128], buf[65536];
        SQLSMALLINT nl;
        SQLDescribeColA(s, i, name, sizeof(name), &nl, nullptr, nullptr, nullptr, nullptr);
        SQLLEN ind;
        auto rc = SQLGetData(s, i, SQL_C_CHAR, buf, sizeof(buf), &ind);
        r.v[trimLower(reinterpret_cast<char *>(name))] =
            (SQL_SUCCEEDED(rc) && ind != SQL_NULL_DATA) ? reinterpret_cast<char *>(buf) : "";
      }
      rows.push_back(std::move(r));
    }
    SQLFreeHandle(SQL_HANDLE_STMT, s);
    return rows;
  }
  void execute(const std::string &sql, const std::vector<std::string> &args = {}) {
    std::lock_guard<std::mutex> l(mutex_);
    auto s = statement(sql, args);
    SQLFreeHandle(SQL_HANDLE_STMT, s);
  }
  std::string executeInsert(const std::string &sql, const std::vector<std::string> &args = {}) {
    std::lock_guard<std::mutex> l(mutex_);
    auto s = statement(sql, args);
    SQLFreeHandle(SQL_HANDLE_STMT, s);
    auto idStatement =
        statement(access_ ? "SELECT @@IDENTITY AS id" : "SELECT LAST_INSERT_ID() AS id", {});
    SQLCHAR value[64] = {};
    SQLLEN indicator = 0;
    auto rc = SQLFetch(idStatement);
    std::string id = "0";
    if (SQL_SUCCEEDED(rc) &&
        SQL_SUCCEEDED(SQLGetData(idStatement, 1, SQL_C_CHAR, value, sizeof(value), &indicator)) &&
        indicator != SQL_NULL_DATA)
      id = reinterpret_cast<char *>(value);
    SQLFreeHandle(SQL_HANDLE_STMT, idStatement);
    return id;
  }
};

Database *db;
struct Session {
  int user;
  std::string role, name;
  std::chrono::steady_clock::time_point expires;
};
std::map<std::string, Session> sessions;
std::mutex sessionsMutex;
Json obj() { return Json::object(); }
Json::list arr() { return {}; }
crow::response response(int status, Json body) {
  crow::response r(status, body.dump());
  r.set_header("Content-Type", "application/json; charset=utf-8");
  r.set_header("Access-Control-Allow-Origin", "*");
  r.set_header("Access-Control-Allow-Headers", "Content-Type, Authorization");
  r.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
  return r;
}
crow::response fail(int s, const std::string &m) {
  Json j = obj();
  j["error"] = m;
  return response(s, std::move(j));
}
std::string field(const crow::json::rvalue &b, const char *k, const std::string &d = "") {
  try {
    if (b.has(k))
      return b[k].s();
  } catch (...) {
  }
  return d;
}
bool validEmail(const std::string &s) {
  auto p = s.find('@');
  return p > 0 && p != std::string::npos && s.find('.', p) != std::string::npos && s.size() < 255;
}
std::string bearer(const crow::request &req) {
  auto h = req.get_header_value("Authorization");
  return h.rfind("Bearer ", 0) == 0 ? h.substr(7) : "";
}
bool auth(const crow::request &req, Session &out) {
  std::lock_guard<std::mutex> l(sessionsMutex);
  auto i = sessions.find(bearer(req));
  if (i == sessions.end() || i->second.expires < std::chrono::steady_clock::now())
    return false;
  out = i->second;
  return true;
}
void revokeSession(const crow::request &req) {
  auto token = bearer(req);
  if (token.empty())
    return;
  std::lock_guard<std::mutex> l(sessionsMutex);
  sessions.erase(token);
}
Json userJson(const Session &s) {
  Json j = obj();
  j["id"] = s.user;
  j["name"] = s.name;
  j["role"] = s.role;
  return j;
}
Json rowJson(const Row &r, const std::vector<std::string> &keys) {
  Json j = obj();
  for (auto &k : keys)
    j[k] = r[k];
  return j;
}
int asInt(const std::string &s) {
  try {
    return std::stoi(s);
  } catch (...) {
    return 0;
  }
}
crow::response registerAccount(const crow::request &req) {
  try {
    auto b = crow::json::load(req.body);
    if (!b)
      return fail(400, "Request body must be valid JSON");
    auto name = field(b, "name"), email = trimLower(field(b, "email")), pw = field(b, "password"),
         role = field(b, "role", "candidate");
    if (name.size() < 2 || name.size() > 120)
      return fail(400, "Name must be 2-120 characters");
    if (!validEmail(email))
      return fail(400, "Enter a valid email address");
    if (pw.size() < 10 || pw.size() > 200)
      return fail(400, "Password must be at least 10 characters");
    if (role != "candidate" && role != "employer")
      return fail(400, "Role must be candidate or employer");
    if (!db->query("SELECT id FROM users WHERE email=?", {email}).empty())
      return fail(409, "An account with that email already exists");
    auto salt = randomHex(16);
    auto newId = db->executeInsert(
        "INSERT INTO users (name,email,password_hash,salt,role) VALUES (?,?,?,?,?)",
        {name, email, passwordHash(pw, salt), salt, role});
    Session s{asInt(newId), role, name, std::chrono::steady_clock::now() + std::chrono::hours(12)};
    auto token = randomHex();
    {
      std::lock_guard<std::mutex> l(sessionsMutex);
      sessions[token] = s;
    }
    Json j = obj();
    j["token"] = token;
    j["user"] = userJson(s);
    return response(201, std::move(j));
  } catch (const std::exception &e) {
    std::cerr << "Registration error: " << e.what() << "\n";
    return fail(500, "Account creation failed: " + std::string(e.what()));
  }
}
crow::response loginAccount(const crow::request &req) {
  try {
    auto b = crow::json::load(req.body);
    if (!b)
      return fail(400, "Request body must be valid JSON");
    auto email = trimLower(field(b, "email")), pw = field(b, "password");
    auto rows =
        db->query("SELECT id,name,email,password_hash,salt,role FROM users WHERE email=?", {email});
    if (rows.empty() || passwordHash(pw, rows[0]["salt"]) != rows[0]["password_hash"])
      return fail(401, "Email or password is incorrect");
    Session s{asInt(rows[0]["id"]), rows[0]["role"], rows[0]["name"],
              std::chrono::steady_clock::now() + std::chrono::hours(12)};
    auto token = randomHex();
    {
      std::lock_guard<std::mutex> l(sessionsMutex);
      sessions[token] = s;
    }
    Json j = obj();
    j["token"] = token;
    j["user"] = userJson(s);
    return response(200, std::move(j));
  } catch (const std::exception &e) {
    std::cerr << "Login error: " << e.what() << "\n";
    return fail(500, "Sign in failed: " + std::string(e.what()));
  }
}
} // namespace

int main() {
  try {
    Database database;
    db = &database;
    crow::SimpleApp app;
    CROW_ROUTE(app, "/api/health").methods(crow::HTTPMethod::Get)([] {
      Json j = obj();
      j["status"] = "ok";
      j["database"] = "connected";
      return response(200, std::move(j));
    });
    CROW_ROUTE(app, "/api/auth/register")
        .methods(crow::HTTPMethod::Post)(
            [](const crow::request &req) { return registerAccount(req); });
    CROW_ROUTE(app, "/api/auth/login")
        .methods(crow::HTTPMethod::Post)(
            [](const crow::request &req) { return loginAccount(req); });
    CROW_ROUTE(app, "/api/auth/me").methods(crow::HTTPMethod::Get)([](const crow::request &req) {
      Session s;
      if (!auth(req, s))
        return fail(401, "Sign in to continue");
      Json j = obj();
      j["user"] = userJson(s);
      return response(200, std::move(j));
    });
    CROW_ROUTE(app, "/api/auth/logout")
        .methods(crow::HTTPMethod::Post)([](const crow::request &req) {
          Session s;
          if (!auth(req, s))
            return fail(401, "Sign in to continue");
          revokeSession(req);
          Json j = obj();
          j["message"] = "Signed out";
          return response(200, std::move(j));
        });
    CROW_ROUTE(app, "/api/profile").methods(crow::HTTPMethod::Get)([](const crow::request &req) {
      Session s;
      if (!auth(req, s))
        return fail(401, "Sign in to continue");
      auto rows =
          db->query("SELECT name,email,phone,headline,location,bio,skills,experience,education "
                    "FROM users WHERE id=?",
                    {std::to_string(s.user)});
      if (rows.empty())
        return fail(404, "Profile not found");
      Json j = obj();
      j["profile"] = rowJson(rows[0], {"name", "email", "phone", "headline", "location", "bio",
                                       "skills", "experience", "education"});
      return response(200, std::move(j));
    });
    CROW_ROUTE(app, "/api/profile").methods(crow::HTTPMethod::Put)([](const crow::request &req) {
      Session s;
      if (!auth(req, s))
        return fail(401, "Sign in to continue");
      if (s.role != "candidate")
        return fail(403, "Candidate profile access required");
      auto b = crow::json::load(req.body);
      if (!b)
        return fail(400, "Request body must be valid JSON");
      auto name = field(b, "name"), phone = field(b, "phone"), headline = field(b, "headline"),
           location = field(b, "location"), bio = field(b, "bio"), skills = field(b, "skills"),
           experience = field(b, "experience"), education = field(b, "education");
      if (name.size() < 2 || name.size() > 120)
        return fail(400, "Name must be 2 to 120 characters");
      if (headline.size() > 255 || phone.size() > 80 || location.size() > 255)
        return fail(400, "One or more profile fields are too long");
      db->execute(
          "UPDATE users SET "
          "name=?,phone=?,headline=?,location=?,bio=?,skills=?,experience=?,education=? WHERE id=?",
          {name, phone, headline, location, bio, skills, experience, education,
           std::to_string(s.user)});
      {
        std::lock_guard<std::mutex> l(sessionsMutex);
        for (auto &entry : sessions)
          if (entry.second.user == s.user)
            entry.second.name = name;
      }
      Json j = obj();
      j["message"] = "Profile and resume saved";
      return response(200, std::move(j));
    });
    CROW_ROUTE(app, "/api/jobs").methods(crow::HTTPMethod::Get)([](const crow::request &req) {
      auto search = req.url_params.get("q"), loc = req.url_params.get("location"),
           type = req.url_params.get("type"), category = req.url_params.get("category");
      std::string sql = "SELECT "
                        "j.id,j.title,j.company,j.location,j.job_type,j.category,j.salary,j."
                        "description,j.status,u.name AS employer FROM jobs j JOIN users u ON "
                        "u.id=j.employer_id WHERE j.status='published'";
      std::vector<std::string> a;
      if (search) {
        sql += " AND (j.title LIKE ? OR j.company LIKE ? OR j.description LIKE ?)";
        std::string q = "%" + std::string(search) + "%";
        a.insert(a.end(), {q, q, q});
      }
      if (loc) {
        sql += " AND j.location LIKE ?";
        a.push_back("%" + std::string(loc) + "%");
      }
      if (type) {
        sql += " AND j.job_type=?";
        a.push_back(type);
      }
      if (category) {
        sql += " AND j.category=?";
        a.push_back(category);
      }
      sql += " ORDER BY j.id DESC";
      auto rows = db->query(sql, a);
      auto out = arr();
      for (auto &r : rows) {
        auto j = rowJson(r, {"id", "title", "company", "location", "job_type", "category", "salary",
                             "description", "employer"});
        out.emplace_back(std::move(j));
      }
      Json j = obj();
      j["jobs"] = std::move(out);
      j["count"] = rows.size();
      return response(200, std::move(j));
    });
    CROW_ROUTE(app, "/api/jobs/<int>")
        .methods(crow::HTTPMethod::Get)([](const crow::request &, int id) {
          auto rows = db->query("SELECT "
                                "j.id,j.title,j.company,j.location,j.job_type,j.category,j.salary,"
                                "j.description,u.name AS employer FROM jobs j JOIN users u ON "
                                "u.id=j.employer_id WHERE j.id=? AND j.status='published'",
                                {std::to_string(id)});
          if (rows.empty())
            return fail(404, "Job not found");
          Json j = obj();
          j["job"] = rowJson(rows[0], {"id", "title", "company", "location", "job_type", "category",
                                       "salary", "description", "employer"});
          return response(200, std::move(j));
        });
    CROW_ROUTE(app, "/api/jobs").methods(crow::HTTPMethod::Post)([](const crow::request &req) {
      Session s;
      if (!auth(req, s))
        return fail(401, "Sign in to continue");
      if (s.role != "employer" && s.role != "admin")
        return fail(403, "Employer access required");
      auto b = crow::json::load(req.body);
      if (!b)
        return fail(400, "Request body must be valid JSON");
      auto title = field(b, "title"), company = field(b, "company"),
           location = field(b, "location"), type = field(b, "job_type", "Full-time"),
           category = field(b, "category", "Other"), salary = field(b, "salary"),
           description = field(b, "description");
      if (title.size() < 3 || company.empty() || location.empty() || description.size() < 20)
        return fail(400,
                    "Add a title, company, location, and a description of at least 20 characters");
      auto newId = db->executeInsert(
          "INSERT INTO jobs "
          "(employer_id,title,company,location,job_type,category,salary,description,status) VALUES "
          "(?,?,?,?,?,?,?,?,'published')",
          {std::to_string(s.user), title, company, location, type, category, salary, description});
      Json j = obj();
      j["id"] = newId;
      j["message"] = "Job published";
      return response(201, std::move(j));
    });
    CROW_ROUTE(app, "/api/employer/jobs")
        .methods(crow::HTTPMethod::Get)([](const crow::request &req) {
          Session s;
          if (!auth(req, s))
            return fail(401, "Sign in to continue");
          if (s.role != "employer" && s.role != "admin")
            return fail(403, "Employer access required");
          auto rows = db->query(
              s.role == "admin"
                  ? "SELECT id,title,company,location,job_type,category,salary,description,status "
                    "FROM jobs ORDER BY id DESC"
                  : "SELECT id,title,company,location,job_type,category,salary,description,status "
                    "FROM jobs WHERE employer_id=? ORDER BY id DESC",
              s.role == "admin" ? std::vector<std::string>{}
                                : std::vector<std::string>{std::to_string(s.user)});
          auto out = arr();
          for (auto &r : rows) {
            auto j = rowJson(r, {"id", "title", "company", "location", "job_type", "category",
                                 "salary", "description", "status"});
            auto count =
                db->query("SELECT COUNT(*) AS n FROM applications WHERE job_id=?", {r["id"]});
            j["application_count"] = count.empty() ? "0" : count[0]["n"];
            out.emplace_back(std::move(j));
          }
          Json j = obj();
          j["jobs"] = std::move(out);
          return response(200, std::move(j));
        });
    CROW_ROUTE(app, "/api/jobs/<int>")
        .methods(crow::HTTPMethod::Put)([](const crow::request &req, int id) {
          Session s;
          if (!auth(req, s))
            return fail(401, "Sign in to continue");
          auto rows = db->query("SELECT employer_id FROM jobs WHERE id=?", {std::to_string(id)});
          if (rows.empty())
            return fail(404, "Job not found");
          if (s.role != "admin" &&
              !(s.role == "employer" && asInt(rows[0]["employer_id"]) == s.user))
            return fail(403, "You cannot edit this job");
          auto b = crow::json::load(req.body);
          if (!b)
            return fail(400, "Request body must be valid JSON");
          auto title = field(b, "title"), company = field(b, "company"),
               location = field(b, "location"), type = field(b, "job_type"),
               category = field(b, "category", "Other"), salary = field(b, "salary"),
               description = field(b, "description");
          if (title.size() < 3 || company.empty() || location.empty() || description.size() < 20)
            return fail(400, "Job details are incomplete");
          db->execute(
              "UPDATE jobs SET "
              "title=?,company=?,location=?,job_type=?,category=?,salary=?,description=? WHERE "
              "id=?",
              {title, company, location, type, category, salary, description, std::to_string(id)});
          Json j = obj();
          j["message"] = "Job updated";
          return response(200, std::move(j));
        });
    CROW_ROUTE(app, "/api/jobs/<int>")
        .methods(crow::HTTPMethod::Delete)([](const crow::request &req, int id) {
          Session s;
          if (!auth(req, s))
            return fail(401, "Sign in to continue");
          auto rows = db->query("SELECT employer_id FROM jobs WHERE id=?", {std::to_string(id)});
          if (rows.empty())
            return fail(404, "Job not found");
          if (s.role != "admin" &&
              !(s.role == "employer" && asInt(rows[0]["employer_id"]) == s.user))
            return fail(403, "You cannot delete this job");
          db->execute("DELETE FROM applications WHERE job_id=?", {std::to_string(id)});
          db->execute("DELETE FROM jobs WHERE id=?", {std::to_string(id)});
          Json j = obj();
          j["message"] = "Job deleted";
          return response(200, std::move(j));
        });
    CROW_ROUTE(app, "/api/jobs/<int>/apply")
        .methods(crow::HTTPMethod::Post)([](const crow::request &req, int id) {
          Session s;
          if (!auth(req, s))
            return fail(401, "Sign in to apply");
          if (s.role != "candidate")
            return fail(403, "Candidate access required");
          if (db->query("SELECT id FROM jobs WHERE id=? AND status='published'",
                        {std::to_string(id)})
                  .empty())
            return fail(404, "Job not found");
          if (!db->query("SELECT id FROM applications WHERE job_id=? AND candidate_id=?",
                         {std::to_string(id), std::to_string(s.user)})
                   .empty())
            return fail(409, "You already applied to this job");
          auto b = crow::json::load(req.body);
          auto letter = b ? field(b, "cover_letter") : "";
          if (letter.size() < 20)
            return fail(400, "Cover letter must be at least 20 characters");
          db->execute("INSERT INTO applications (job_id,candidate_id,cover_letter,status) VALUES "
                      "(?,?,?,'Under review')",
                      {std::to_string(id), std::to_string(s.user), letter});
          Json j = obj();
          j["message"] = "Application submitted";
          return response(201, std::move(j));
        });
    CROW_ROUTE(app, "/api/applications")
        .methods(crow::HTTPMethod::Get)([](const crow::request &req) {
          Session s;
          if (!auth(req, s))
            return fail(401, "Sign in to continue");
          std::string sql;
          std::vector<std::string> a;
          if (s.role == "candidate") {
            sql = "SELECT "
                  "a.id,a.job_id,a.status,a.cover_letter,j.title,j.company,j.location,j.job_type "
                  "FROM applications a JOIN jobs j ON j.id=a.job_id WHERE a.candidate_id=? ORDER "
                  "BY a.id DESC";
            a = {std::to_string(s.user)};
          } else if (s.role == "employer") {
            sql = "SELECT a.id,a.status,a.cover_letter,j.title,j.company,u.name AS "
                  "candidate,u.headline,u.location,u.bio,u.skills,u.experience,u.education FROM "
                  "applications a JOIN jobs j ON j.id=a.job_id JOIN users u ON u.id=a.candidate_id "
                  "WHERE j.employer_id=? ORDER BY a.id DESC";
            a = {std::to_string(s.user)};
          } else
            return fail(403, "Application access required");
          auto rows = db->query(sql, a);
          auto out = arr();
          for (auto &r : rows)
            out.emplace_back(rowJson(r, {"id", "job_id", "status", "cover_letter", "title",
                                         "company", "location", "job_type", "candidate", "headline",
                                         "bio", "skills", "experience", "education"}));
          Json j = obj();
          j["applications"] = std::move(out);
          return response(200, std::move(j));
        });
    CROW_ROUTE(app, "/api/applications/<int>/status")
        .methods(crow::HTTPMethod::Put)([](const crow::request &req, int id) {
          Session s;
          if (!auth(req, s))
            return fail(401, "Sign in to continue");
          if (s.role != "employer" && s.role != "admin")
            return fail(403, "Employer access required");
          auto b = crow::json::load(req.body);
          auto status = b ? field(b, "status") : "";
          if (status != "Under review" && status != "Shortlisted" && status != "Rejected" &&
              status != "Hired")
            return fail(400, "Choose a valid application status");
          auto rows = db->query(
              "SELECT j.employer_id FROM applications a JOIN jobs j ON j.id=a.job_id WHERE a.id=?",
              {std::to_string(id)});
          if (rows.empty())
            return fail(404, "Application not found");
          if (s.role != "admin" && asInt(rows[0]["employer_id"]) != s.user)
            return fail(403, "You cannot manage this application");
          db->execute("UPDATE applications SET status=? WHERE id=?", {status, std::to_string(id)});
          Json j = obj();
          j["message"] = "Application status updated";
          return response(200, std::move(j));
        });
    CROW_ROUTE(app, "/api/admin/stats")
        .methods(crow::HTTPMethod::Get)([](const crow::request &req) {
          Session s;
          if (!auth(req, s))
            return fail(401, "Sign in to continue");
          if (s.role != "admin")
            return fail(403, "Admin access required");
          Json j = obj();
          j["users"] = db->query("SELECT COUNT(*) AS n FROM users")[0]["n"];
          j["jobs"] = db->query("SELECT COUNT(*) AS n FROM jobs")[0]["n"];
          j["applications"] = db->query("SELECT COUNT(*) AS n FROM applications")[0]["n"];
          return response(200, std::move(j));
        });
    CROW_ROUTE(app, "/api/<path>")
        .methods(crow::HTTPMethod::Options)(
            [](const crow::request &, std::string) { return response(204, obj()); });
    CROW_ROUTE(app, "/")([] {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/jobs")([] {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/jobs/<int>")([](int) {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/candidate")([] {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/employer")([] {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/resume")([] {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/admin")([] {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/login")([] {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/signup")([] {
      crow::response r;
      r.set_static_file_info("public/index.html");
      return r;
    });
    CROW_ROUTE(app, "/<path>")([](const crow::request &, std::string path) {
      if (path.rfind("api/", 0) == 0)
        return fail(404, "API route not found");
      if (path == "styles.css" || path == "app.js")
        path = "public/" + path;
      if (path.rfind("public/", 0) == 0) {
        crow::response asset;
        asset.set_static_file_info(path);
        return asset;
      }
      if (path.find('.') != std::string::npos)
        return fail(404, "Static file not found");
      crow::response page;
      page.set_static_file_info("public/index.html");
      return page;
    });
    app.port(std::stoi(env("PORT", "8080"))).multithreaded().run();
  } catch (const std::exception &e) {
    std::cerr << "Startup/runtime error: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
