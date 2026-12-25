# PlaceBridge 🎓
> **Modern Native Campus Placement Management System**  
> *Built with C++17, Qt 6 Widgets, and SQLite — Engineered with core Object-Oriented Programming (OOP) principles.*

---

[![C++17](https://img.shields.io/badge/C++-17-blue.svg?style=flat&logo=c%2B%2B)](https://en.cppreference.com/w/cpp/17)
[![Qt 6](https://img.shields.io/badge/Qt-6.11%2B-green.svg?style=flat&logo=qt)](https://www.qt.io/)
[![CMake](https://img.shields.io/badge/CMake-3.16%2B-orange.svg?style=flat&logo=cmake)](https://cmake.org/)
[![Platform](https://img.shields.io/badge/Platform-Windows-lightgrey.svg?style=flat&logo=windows)](https://www.microsoft.com/windows)
[![Tests](https://img.shields.io/badge/Tests-100%25%20Passing-brightgreen.svg?style=flat)]()

---

## 📌 Overview

**PlaceBridge** is a desktop application for students, recruiters, department coordinators, and placement officers to manage campus recruitment from a shared, persistent source of placement records.

Built with C++17 and Qt Widgets, it includes role-based workflows for drive eligibility, applications, interviews, offers, document management, and placement analytics.

### Recent workflow improvements

- **Resume Studio** now pairs its readiness score with actionable section links and inline ATS guidance. Students can save a generated A4 resume directly to the Document Vault for Quick Apply or export it locally as a PDF.
- **Interview Prep** combines a persistent six-step checklist and company/stage/keyword question filters with a timed mock interview coach. Practice drafts and question counts are saved locally.

---

## 🖼️ Application Screenshots

<div align="center">

### 1. Welcome & Authentication
*Role-aware landing page and secure sign-in*
![Login Screen](docs/screenshots/login.png)

<br/>

### 2. Placement Officer Dashboard
*Filterable placement KPIs, branch and CTC analytics, recruitment funnel, offer tracking, and at-risk students*
![Admin Dashboard](docs/screenshots/admin-dashboard.png)

<br/>

### 3. Student Portal
*Personalized opportunities, application progress, and placement status*
![Student Portal](docs/screenshots/student-portal.png)

<br/>

### 4. Resume Studio
*Section-based resume builder, live preview, readiness score, and PDF export*
![Resume Studio](docs/screenshots/resume-studio.png)

<br/>

### 5. Interview Prep
*Company-wise question bank and persistent preparation checklist*
![Interview Prep](docs/screenshots/interview-prep.png)

<br/>

### 6. Placement Reports
*Placement rates, branch breakdowns, compensation brackets, and data exports*
![Placement Reports & Analytics](docs/screenshots/reports-analytics.png)

</div>

*Screenshots use the application's seeded demonstration records; displayed metrics are calculated from those records.*

---

## ✨ Key Features & Capabilities

- **Modern Dark-Glass UI**: Consistent midnight-navy (`#070D16`) glassmorphism theme with emerald-teal (`#10B981 → #2DD4BF`) gradients across Landing/Auth, Student Portal, Recruiter Suite, and Placement Office workspaces.

### 👥 1. Role-Based Access Control (4 Roles)
- **Placement Office (Admin)**: Review actual placement metrics, filter by academic year, branch, and drive tier, monitor recruitment stages and at-risk students, click dashboard funnel, company, student, and drive rows to inspect their records, approve recruiter drives, and export reports.
- **Department Coordinator**: Filter and review candidates within their assigned branch, monitor academic compliance, and issue branch-specific notices.
- **Corporate Recruiter**: Post roles with eligibility criteria, filter the candidate roster, bulk-update pipeline stages on the Hiring Kanban/workflow, schedule interviews with conflict checks, extend offers, and export shortlists.
- **Student**: Review profile readiness and independent verification status, inspect upcoming deadlines and next interviews, click any active application for a 6-stage recruitment timeline (`Application Submitted → Aptitude → Technical → HR → Offer Extended → Accepted/Declined`), accept or decline offers with confirmation and persistent records, Quick Apply with resume selection, manage documents, build ATS resumes, and rehearse with timed interview prep.

### 🎯 2. Intelligent Drive & Placement Management
- **Tier-based Placement Policy**: Support for Regular, Dream, and Super Dream tiers with configurable max-offer limits.
- **Automatic Eligibility Engine**: Real-time evaluation against CGPA cutoffs, active backlog restrictions, eligible degree branches, and passout batches.
- **Application Pipeline**: Multi-round progression tracking (Aptitude $\rightarrow$ Technical Interview $\rightarrow$ HR Round $\rightarrow$ Offer).
- **Conflict-Aware Interview Calendar**: Automatic collision detection preventing overlapping interview schedules.

### 📄 3. Integrated Resume Studio & Interview Prep
- Interactive live resume builder with **Modern**, **Classic**, and **Minimal** templates, live zoom (`75%–125%`), margin toggle, and page counter.
- **Actionable Strength Card & ATS Tips**: Real-time resume strength score with one-click section jump links for missing fields plus inline ATS guidance for Professional Summary and Technical Skills.
- **One-Click Exports**: `Import from Profile`, `Save to Vault` (exports A4 PDF bytes straight to the student's Document Vault for Quick Apply), and local **PDF Export** via Qt PrintSupport.
- **Document Vault**: Upload, preview, download, and delete resumes, academic marksheets, supporting documents, and generated offer acceptance records.
- **Interview Prep Workspace**:
  - Persistent 6-step Readiness Checklist with progress tracking.
  - Stage & keyword filters (`All`, `Aptitude`, `Technical`, `HR`, `FAQ`) across company tabs (`TCS`, `Infosys`, `Accenture`, `Wipro`, `Capgemini`, plus active application companies auto-prioritized).
  - **Timed Mock Interview Coach**: Built-in Start/Pause/Reset target timer, STAR/Technical/Aptitude framework tips, auto-saved local drafts, and live practiced question counter.

### 📊 4. Real-Time Placement Analytics & Reporting
- Filterable placement KPIs, branch-normalized analytics, compensation brackets, an interactive recruitment funnel, and offer tracking.
- Multi-format data export: **PDF**, **CSV**, and **XLSX**.

### 🔍 5. Productivity & Global Navigation
- **Command Palette (`Ctrl + K`)**: Global instant search across students, companies, drives, and scheduled events with role-aware privacy masking.
- **Smart Reminders**: Automated notifications dispatched 48 hours prior to interview rounds or deadline cutoffs.
- **Secure Password Recovery**: Built-in 15-minute cryptographically signed one-time reset tokens (no external SMTP server dependency needed).

### 🔒 6. Enterprise-Grade Security
- Salted **PBKDF2-HMAC-SHA-256** password hashing.
- Constant-time hash verification against timing attacks.
- Brute-force lockout protection and security audit logging.

---

## 🏗️ Architecture & OOP Implementation

PlaceBridge is built from the ground up leveraging fundamental Object-Oriented design principles:

```mermaid
classDiagram
    class User {
        <<abstract>>
        +role() QString*
        +accountRole() Permissions_Role*
        +canManageDrives() bool
        +canManageStudents() bool
    }
    class Student {
        -cgpa: double
        -branch: QString
        -backlogs: int
        +role() QString
        +accountRole() Permissions_Role
    }
    class Company {
        -companyName: QString
        -ctc: double
        -tier: PlacementTier
        +role() QString
        +accountRole() Permissions_Role
    }
    class PlacementOfficer {
        -officerId: QString
        +role() QString
        +accountRole() Permissions_Role
    }
    class DepartmentCoordinator {
        -department: QString
        +role() QString
        +accountRole() Permissions_Role
    }

    User <|-- Student : Inheritance
    User <|-- Company : Inheritance
    User <|-- PlacementOfficer : Inheritance
    User <|-- DepartmentCoordinator : Inheritance

    class MainWindow {
        -dataStore: DataStore
        -currentUser: std::unique_ptr~User~
    }
    MainWindow *-- DataStore : Composition
    MainWindow *-- User : Polymorphic Session

    class DataStore {
        +authenticate()
        +drives()
        +applications()
    }
    DataStore --> Student : Encapsulates
    DataStore --> Company : Encapsulates
```

| OOP Concept | Implementation Details |
|---|---|
| **Abstraction** | Pure virtual methods in base class `User` (`role()`, `accountRole()`), hiding persistence and SQL details behind `DataStore`. |
| **Inheritance** | Hierarchical specialization: `Student`, `Company`, `PlacementOfficer`, and `DepartmentCoordinator` inherit from base `User`. |
| **Polymorphism** | Role-aware runtime behavior: `std::unique_ptr<User>` in `MainWindow` executes dynamic role checks and customized permissions. |
| **Encapsulation** | Strict data hiding inside `DataStore` with prepared SQL statements, private attributes, and validated getters/setters. |
| **Composition** | `MainWindow` aggregates `DataStore`, `ThemeEngine`, and polymorphic page controllers. |

---

## 🛠️ Tech Stack

- **Core Language**: C++17
- **GUI Framework**: Qt 6.11+ Widgets
- **Database Engine**: SQLite 3 (via QtSql with prepared queries)
- **Build System**: CMake 3.16+ / Ninja
- **Compiler Support**: MinGW GCC 13+ / MSVC 2019/2022
- **Testing**: QtTest Framework & CTest integration

---

## 🚀 Quick Start Guide

### Prerequisites
1. **Qt 6 SDK** (including `Widgets`, `Sql`, `PrintSupport`, `Network`)
2. **CMake 3.16+** & **Ninja**
3. C++17 compatible compiler (MinGW 64-bit or MSVC)

### Build Instructions

```powershell
# 1. Clone repository
git clone https://github.com/tiwariprachi3007/PlaceBridge-Placement-Portal.git
cd PlaceBridge-Placement-Portal

# 2. Configure build with CMake
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON

# 3. Build project
cmake --build build --config Release

# 4. Run automated test suite
ctest --test-dir build --output-on-failure

# 5. Launch application
.\build\PlaceBridge.exe
```

---

## 🔑 Pre-Configured Demo Accounts

Use these pre-loaded accounts to test different roles:

| Role | Email Address | Password | Permissions |
|---|---|---|---|
| **Admin (Placement Head)** | `officer@placebridge.edu` | `admin123` | Full administrative & approval access |
| **Student** | `rahul.sharma@placebridge.edu` | `student123` | Profile, drive discovery & applications |
| **Corporate Recruiter** | `recruiter@accenture.com` | `recruit123` | Job posting, round management & evaluation |

---

## 🧪 Testing & Verification

The project includes domain, login, page/workflow, and Resume Studio tests built with **QtTest**:

```powershell
ctest --test-dir build --output-on-failure
```

```text
100% tests passed, 0 tests failed out of 4
  - Test #1: PlaceBridgeTests (Domain models, validators & policies)
  - Test #2: PlaceBridgeLoginTests (Authentication & role switching)
  - Test #3: PlaceBridgePageTests (Page instantiation & workflow smoke tests)
  - Test #4: PlaceBridgeResumeTests (Resume Studio rendering & PDF exporter)
```

---

## 📁 Repository Structure

```
PlaceBridge/
├── CMakeLists.txt              # Top-level build configuration
├── main.cpp                    # Application entry point
├── mainwindow.h                # Main window & session lifecycle
├── DataManager.h / .cpp        # Centralized SQLite data repository
├── SecurityManager.h / .cpp    # Cryptographic hashing & audit logging
├── SystemServices.h / .cpp     # Background helpers & notification queue
├── student/                    # Student entity & resume definitions
├── company/                    # Recruiter & drive management models
├── placement_officer/          # Placement coordinator business logic
├── ui/                         # Qt Widgets UI pages & views
│   ├── login_page.h            # Welcome & authentication portal
│   ├── dashboard_page.h        # Placement statistics & quick actions
│   ├── student_portal.h        # Student portal, document vault & timed interview prep
│   ├── recruiter_page.h        # Corporate recruiter hiring suite & offer workflow
│   ├── resume_studio.h         # Interactive resume builder, ATS score & PDF/vault export
│   ├── drives_page.h           # Drive listings & filtering
│   ├── calendar_page.h         # Interview scheduling & conflicts
│   ├── reports_page.h          # Analytics & data export
│   └── theme.h                 # Dynamic light/dark styling system
├── tests/                      # QtTest test suites
└── docs/                       # Project documentation & screenshots
    └── screenshots/            # UI preview assets
```

---

## 📄 License

This project is licensed under the [MIT License](LICENSE).
