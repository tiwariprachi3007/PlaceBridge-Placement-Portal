// Smoke test for the redesigned UI: builds every page for every role against a
// seeded in-memory store and exercises the main placement workflows end to end.
// A page that crashes, denies a role that should see it, or renders empty is the
// failure mode a pure data-layer test cannot catch.
#include "theme.h"
#include "context.h"
#include "dialogs.h"
#include "search_dialog.h"
#include "login_page.h"
#include "dashboard_page.h"
#include "drives_page.h"
#include "students_page.h"
#include "calendar_page.h"
#include "reports_page.h"
#include "student_portal.h"
#include "recruiter_page.h"
#include "applications_page.h"
#include "activity_page.h"
#include "settings_page.h"
#include "resume_studio.h"
#include "placement_officer.h"

#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

namespace {

const char *kAdmin = "officer@placebridge.edu";
const char *kStudent = "rahul.sharma@placebridge.edu";
const char *kRecruiter = "recruiter@accenture.com";

// Any page is a QWidget; show it at a realistic size and let it lay out.
void realize(QWidget *page, int width = 1280, int height = 820) {
    page->resize(width, height);
    page->show();
    QCoreApplication::processEvents();
}

int descendants(QWidget *page) { return page->findChildren<QWidget *>().size(); }

} // namespace

class PageTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { Theme::install(*qApp); }

    // ---------------------------------------------------------------- theme
    void themeTokensCoverBothModes() {
        for (const QString &mode : QStringList{ "Light", "Dark" }) {
            QSettings().setValue("theme/mode", mode);
            Theme::invalidateTokens();
            const Theme::Tokens t = Theme::tokens();
            for (const QString &value : { t.background, t.surface, t.surfaceAlt, t.border, t.text,
                                          t.textMuted, t.accent, t.accentSoft, t.accentText,
                                          t.sidebar, t.sidebarText, t.success, t.warning, t.danger })
                QVERIFY2(QColor(value).isValid(), qPrintable(mode + " token: " + value));
            // text must stay readable against the surface it sits on
            QVERIFY(qAbs(QColor(t.text).lightness() - QColor(t.surface).lightness()) > 80);
            const QString sheet = Theme::stylesheet();
            QVERIFY(sheet.size() > 2000);
            QVERIFY2(!sheet.contains('@'), "every @TOKEN@ placeholder must be substituted");
        }
        QSettings().setValue("theme/mode", "Light");
        Theme::invalidateTokens();
    }

    // ------------------------------------------------------- admin's pages
    void adminPagesBuild() {
        DataStore store(":memory:");
        store.setActor(kAdmin);
        PlacementOfficer officer("Prof. Rajesh Verma", kAdmin, "PO-2024");
        Ctx ctx{ &store, &officer, [](const QString &) {}, [](bool) {} };

        QScopedPointer<DashboardPage> dashboard(new DashboardPage(ctx));
        realize(dashboard.data());
        QVERIFY(descendants(dashboard.data()) > 40);
        auto *seasonFilter = dashboard->findChild<QComboBox *>("placementSeasonFilter");
        auto *branchFilter = dashboard->findChild<QComboBox *>("placementBranchFilter");
        auto *tierFilter = dashboard->findChild<QComboBox *>("placementTierFilter");
        auto *filterSummary = dashboard->findChild<QLabel *>("placementFilterSummary");
        QVERIFY(seasonFilter && branchFilter && tierFilter && filterSummary);
        seasonFilter->setCurrentText("2026-27");
        QCOMPARE(filterSummary->text().left(1), QString("1"));
        branchFilter->setCurrentIndex(0);
        tierFilter->setCurrentIndex(0);
        auto *resetFilters = dashboard->findChild<QPushButton *>("placementResetFilters");
        QVERIFY(resetFilters);
        resetFilters->click();
        QCOMPARE(seasonFilter->currentIndex(), 0);

        StudentDialog studentDialog(&store);
        auto *branchSelector = studentDialog.findChild<QComboBox *>("studentBranchSelector");
        QVERIFY(branchSelector);
        QVERIFY(!branchSelector->isEditable());

        QScopedPointer<DrivesPage> drives(new DrivesPage(ctx));
        realize(drives.data());
        QVERIFY(descendants(drives.data()) > 40);

        QScopedPointer<CompaniesPage> companies(new CompaniesPage(ctx));
        realize(companies.data());
        QVERIFY(descendants(companies.data()) > 20);

        QScopedPointer<StudentsPage> students(new StudentsPage(ctx));
        realize(students.data());
        auto *registry = students->findChild<QTableWidget *>();
        QVERIFY(registry);
        QVERIFY2(registry->rowCount() > 0, "the seeded candidates must reach the table");

        QScopedPointer<CalendarPage> calendar(new CalendarPage(ctx));
        realize(calendar.data());
        QVERIFY(descendants(calendar.data()) > 40);

        QScopedPointer<ReportsPage> reports(new ReportsPage(ctx));
        realize(reports.data(), 1280, 800);
        {
            reports->grab().save("C:/Users/Prachi Tiwari/OneDrive/Desktop/oops_pbl_finalized/PlaceBridge_v3.0/PlaceBridge/docs/screenshots/reports-analytics.png");
        }
        // BarChart is a plain QWidget (no Q_OBJECT), so find it by accessible name.
        bool charted = false;
        for (QWidget *child : reports->findChildren<QWidget *>())
            charted |= child->accessibleName() == "Bar chart";
        QVERIFY2(charted, "the placed-by-branch chart must render");

        QScopedPointer<ApplicationsPage> applications(new ApplicationsPage(ctx));
        realize(applications.data());
        auto *pipeline = applications->findChild<QTableWidget *>();
        QVERIFY(pipeline && pipeline->rowCount() > 0);

        QScopedPointer<ActivityPage> activity(new ActivityPage(ctx));
        realize(activity.data());
        QVERIFY(activity->findChild<QTableWidget *>());

        QScopedPointer<SettingsPage> settings(new SettingsPage(ctx));
        realize(settings.data());
        QVERIFY(descendants(settings.data()) > 20);
    }

    void coordinatorSeesOnlyItsBranch() {
        DataStore store(":memory:");
        store.setActor(kAdmin);
        QVERIFY(store.registerAccount("cs.coord@placebridge.edu", "coordinator-pass",
                                      "Department Coordinator", "CS Coordinator",
                                      "Computer Science").isEmpty());
        store.setActor("cs.coord@placebridge.edu");
        DepartmentCoordinator coordinator("CS Coordinator", "cs.coord@placebridge.edu",
                                          "Computer Science");
        Ctx ctx{ &store, &coordinator, [](const QString &) {}, [](bool) {} };

        QScopedPointer<StudentsPage> students(new StudentsPage(ctx));
        realize(students.data());
        auto *table = students->findChild<QTableWidget *>();
        QVERIFY(table);
        QVERIFY(table->rowCount() > 0);
        for (const Student &s : store.students())
            QVERIFY2(normalizeBranchName(s.getCourse()) == "B.Tech CSE",
                     qPrintable("coordinator saw " + s.getCourse()));

        QScopedPointer<DashboardPage> dashboard(new DashboardPage(ctx));
        realize(dashboard.data());
        QVERIFY(descendants(dashboard.data()) > 20);
    }

    // ----------------------------------------------------- student's pages
    void studentPagesAndApplyFlow() {
        DataStore store(":memory:");
        store.setActor(kStudent);
        const auto record = store.findStudent(kStudent);
        QVERIFY(record);
        Student student(*record);
        Ctx ctx{ &store, &student, [](const QString &) {}, [](bool) {} };

        QScopedPointer<StudentPortalPage> portal(new StudentPortalPage(ctx));
        realize(portal.data());
        QVERIFY(descendants(portal.data()) > 40);
        QVERIFY(!portal->findChildren<QFrame *>("studentApplicationCard").isEmpty());

        QVERIFY(store.addStudentDocument(kStudent, "resume-v1.pdf", QByteArray("resume"),
                                         "Resume"));
        QScopedPointer<StudentDocumentsPage> documents(new StudentDocumentsPage(ctx));
        realize(documents.data());
        auto *documentTable = documents->findChild<QTableWidget *>();
        QVERIFY(documentTable);
        QCOMPARE(documentTable->rowCount(), 1);
        QCOMPARE(documentTable->item(0, 2)->text(), QString("Resume"));

        QScopedPointer<InterviewPrepPage> prep(new InterviewPrepPage(ctx));
        realize(prep.data());
        auto *companyTabs = prep->findChild<QTabWidget *>("interviewPrepCompanyTabs");
        QVERIFY(companyTabs);
        QCOMPARE(companyTabs->count(), 5);
        QVERIFY(prep->findChild<QPushButton *>("startMockInterviewHeader"));
        for (int i = 0; i < companyTabs->count(); ++i)
            QVERIFY(qobject_cast<QScrollArea *>(companyTabs->widget(i)));
        QCOMPARE(prep->findChildren<QCheckBox *>().size(), 6);
        auto *prepWorkspace = prep->findChild<QWidget *>("interviewPrepWorkspace");
        auto *prepLayout = prepWorkspace
            ? qobject_cast<QBoxLayout *>(prepWorkspace->layout()) : nullptr;
        QVERIFY(prepLayout);
        QCOMPARE(prepLayout->direction(), QBoxLayout::LeftToRight);
        auto *progressHeadline = prep->findChild<QLabel *>("interviewPrepProgressHeadline");
        QVERIFY(progressHeadline);
        auto *firstCheck = prep->findChild<QCheckBox *>();
        QVERIFY(firstCheck);
        firstCheck->setChecked(true);
        QCOMPARE(store.interviewPrepChecklist(kStudent).size(), 1);
        QVERIFY(progressHeadline->text().startsWith("17% Complete"));
        QVERIFY(!prep->findChildren<QToolButton *>("interviewPrepAccordionHeader").isEmpty());

        QScopedPointer<DrivesPage> drives(new DrivesPage(ctx));
        realize(drives.data());
        QVERIFY(descendants(drives.data()) > 30);

        QScopedPointer<CalendarPage> calendar(new CalendarPage(ctx));
        realize(calendar.data());

        // a student must not reach the admin registry
        QScopedPointer<StudentsPage> students(new StudentsPage(ctx));
        realize(students.data());
        auto *table = students->findChild<QTableWidget *>();
        QVERIFY(table);
        QCOMPARE(table->rowCount(), 1);            // only their own record

        // batched eligibility must agree with the single-drive check
        const auto all = store.eligibilityForVisibleDrives(kStudent);
        QVERIFY(!all.isEmpty());
        for (const Company &drive : store.drives()) {
            const QString key = Application::driveKey(drive.getName(), drive.getJobRole());
            QCOMPARE(all.value(key),
                     store.eligibilityForDrive(kStudent, drive.getName(), drive.getJobRole()));
        }

        // apply to the first drive this student is eligible for, then withdraw
        QString company, role;
        for (const Company &drive : store.drives()) {
            if (drive.getDriveStatus() != "Open") continue;
            const QString key = Application::driveKey(drive.getName(), drive.getJobRole());
            if (!all.value(key).isEmpty()) continue;
            if (store.appliedDriveKeys(student.getName()).contains(key)) continue;
            company = drive.getName();
            role = drive.getJobRole();
            break;
        }
        if (!company.isEmpty()) {
            QVERIFY(store.addApplication({ student.getName(), company, role, "Applied" }));
            QVERIFY(store.appliedDriveKeys(student.getName())
                        .contains(Application::driveKey(company, role)));
            QVERIFY(store.withdrawApplication(student.getName(), company, role));
        }
    }

    void applicationRowsOpenDetailsDialog() {
        DataStore store(":memory:");
        store.setActor(kStudent);
        const auto record = store.findStudent(kStudent);
        QVERIFY(record);
        Student student(*record);
        Ctx ctx{ &store, &student, [](const QString &) {}, [](bool) {} };
        StudentPortalPage portal(ctx);
        realize(&portal);
        const auto rows = portal.findChildren<QFrame *>("studentApplicationCard");
        QVERIFY(!rows.isEmpty());

        bool detailsShown = false;
        bool timelineShown = false;
        QTimer::singleShot(0, [&]() {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || dialog->windowTitle() != "Application details") continue;
                detailsShown = true;
                for (QLabel *label : dialog->findChildren<QLabel *>())
                    timelineShown |= label->text().contains("Recruitment timeline");
                dialog->accept();
                return;
            }
        });
        QTest::mouseClick(rows.first(), Qt::LeftButton);
        QVERIFY(detailsShown);
        QVERIFY(timelineShown);
    }

    void quickApplyChecksEligibilityAndSubmitsWithSelectedResume() {
        DataStore store(":memory:");
        store.setActor(kStudent);
        const auto record = store.findStudent(kStudent);
        QVERIFY(record);
        Student student(*record);
        Ctx ctx{ &store, &student, [](const QString &) {}, [](bool) {} };

        StudentPortalPage withoutResume(ctx);
        realize(&withoutResume);
        auto *firstApply = withoutResume.findChild<QPushButton *>("quickApplyButton");
        QVERIFY(firstApply);
        bool noResumeExplained = false;
        QTimer::singleShot(0, [&]() {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || dialog->windowTitle() != "Quick Apply") continue;
                auto *reason = dialog->findChild<QLabel *>("quickApplyEligibility");
                auto *submit = dialog->findChild<QPushButton *>("quickApplySubmit");
                noResumeExplained = reason && reason->text().contains("Upload a resume") &&
                                    submit && !submit->isEnabled();
                dialog->reject();
                return;
            }
        });
        firstApply->click();
        QVERIFY(noResumeExplained);

        QVERIFY(store.addStudentDocument(kStudent, "resume-selected.pdf",
                                         QByteArray("resume"), "Resume"));
        StudentPortalPage withResume(ctx);
        realize(&withResume);
        auto *apply = withResume.findChild<QPushButton *>("quickApplyButton");
        QVERIFY(apply);
        bool eligibleShown = false;
        QTimer::singleShot(0, [&]() {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || dialog->windowTitle() != "Quick Apply") continue;
                auto *reason = dialog->findChild<QLabel *>("quickApplyEligibility");
                auto *submit = dialog->findChild<QPushButton *>("quickApplySubmit");
                eligibleShown = reason && reason->text() == "Eligible to apply" &&
                                submit && submit->isEnabled();
                QTimer::singleShot(0, []() {
                    for (QWidget *top : QApplication::topLevelWidgets()) {
                        auto *message = qobject_cast<QMessageBox *>(top);
                        if (!message) continue;
                        if (auto *yes = message->button(QMessageBox::Yes)) yes->click();
                        return;
                    }
                });
                if (submit) submit->click();
                return;
            }
        });
        apply->click();
        QVERIFY(eligibleShown);
        QVERIFY(store.hasApplied(student.getName(), "Google", "Software Engineer"));
    }

    void studentAcceptsAnOffer() {
        DataStore store(":memory:");
        store.setActor(kStudent);
        const auto record = store.findStudent(kStudent);
        QVERIFY(record);
        const bool wasVerified = record->isVerified();
        // the seed gives this student an Infosys offer
        QVERIFY(store.acceptOffer(kStudent, "Infosys", "Systems Engineer Specialist"));
        const auto after = store.findStudent(kStudent);
        QVERIFY(after);
        QCOMPARE(after->getStatus(), QString("Placed"));
        QCOMPARE(after->isVerified(), wasVerified);
        bool offerWasAccepted = false;
        for (const Application &application : store.applications()) {
            if (application.company != "Infosys") continue;
            QCOMPARE(application.status, QString("Offer Accepted"));
            QCOMPARE(application.offerDecision, QString("Accepted"));
            offerWasAccepted = true;
        }
        QVERIFY(offerWasAccepted);
        // a second acceptance must be refused by the one-offer policy
        QVERIFY(!store.acceptOffer(kStudent, "TCS Digital", "Associate Software Engineer"));
    }

    void studentDeclinesAnOfferWithoutLosingHistory() {
        DataStore store(":memory:");
        store.setActor(kStudent);
        QVERIFY(store.declineOffer(kStudent, "Infosys", "Systems Engineer Specialist"));
        bool declinedOfferFound = false;
        for (const Application &application : store.applications()) {
            if (application.company != "Infosys") continue;
            QCOMPARE(application.status, QString("Offer Declined"));
            QCOMPARE(application.offerDecision, QString("Declined"));
            declinedOfferFound = true;
        }
        QVERIFY(declinedOfferFound);
        const auto student = store.findStudent(kStudent);
        QVERIFY(student);
        QVERIFY(!student->isPlaced());
    }

    void acceptingOfferStoresOfferAcceptanceRecord() {
        DataStore store(":memory:");
        store.setActor(kStudent);
        const auto record = store.findStudent(kStudent);
        QVERIFY(record);
        Student student(*record);
        Ctx ctx{ &store, &student, [](const QString &) {}, [](bool) {} };
        StudentPortalPage portal(ctx);
        realize(&portal);

        QPushButton *accept = nullptr;
        for (QPushButton *button : portal.findChildren<QPushButton *>())
            if (button->text() == "Accept Offer") accept = button;
        QVERIFY(accept);
        QTimer::singleShot(0, []() {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *message = qobject_cast<QMessageBox *>(widget);
                if (!message) continue;
                if (auto *yes = message->button(QMessageBox::Yes)) yes->click();
                return;
            }
        });
        accept->click();

        const auto documents = store.studentDocuments(kStudent);
        bool offerRecordFound = false;
        for (const VaultDocument &document : documents) {
            if (document.category != "Offer Letter") continue;
            QVERIFY(document.content.startsWith("%PDF"));
            offerRecordFound = true;
        }
        QVERIFY(offerRecordFound);
        const auto placed = store.findStudent(kStudent);
        QVERIFY(placed);
        QCOMPARE(placed->getStatus(), QString("Placed"));
        QVERIFY(!placed->isVerified());
    }

    void studentDocumentsApplicationsAndPrepPersistAcrossRestart() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath("placebridge.sqlite");
        qint64 resumeId = 0;
        {
            DataStore store(databasePath);
            store.setActor(kStudent);
            QVERIFY(store.addStudentDocument(kStudent, "resume-version-2.pdf",
                                             QByteArray("resume contents"), "Resume"));
            const auto documents = store.studentDocuments(kStudent);
            QCOMPARE(documents.size(), 1);
            resumeId = documents.first().id;

            const auto student = store.findStudent(kStudent);
            QVERIFY(student);
            Application application{ student->getName(), "Google", "Software Engineer", "Applied" };
            application.resumeDocumentId = resumeId;
            application.appliedAt = "2026-12-20T04:20:00.000Z";
            QVERIFY(store.addApplication(application));
            QVERIFY(!store.addApplication(application));
            QVERIFY(store.setInterviewPrepChecklist(kStudent, "resume_reviewed", true));
        }
        {
            DataStore store(databasePath);
            store.setActor(kStudent);
            const auto documents = store.studentDocuments(kStudent);
            QCOMPARE(documents.size(), 1);
            QCOMPARE(documents.first().category, QString("Resume"));
            bool applicationPersisted = false;
            for (const Application &application : store.applications()) {
                if (application.company != "Google") continue;
                QCOMPARE(application.resumeDocumentId, resumeId);
                QCOMPARE(application.appliedAt, QString("2026-12-20T04:20:00.000Z"));
                applicationPersisted = true;
            }
            QVERIFY(applicationPersisted);
            QVERIFY(store.interviewPrepChecklist(kStudent).value("resume_reviewed"));
            QVERIFY(store.deleteStudentDocument(kStudent, resumeId));

            const auto student = store.findStudent(kStudent);
            QVERIFY(student);
            Student session(*student);
            Ctx context{ &store, &session, {}, {} };
            InterviewPrepPage prepPage(context);
            realize(&prepPage, 1200, 820);
            auto *filter = prepPage.findChild<QLineEdit *>("interviewPrepSearchFilter");
            auto *badge = prepPage.findChild<QLabel *>("interviewPrepPracticedBadge");
            auto *tabs = prepPage.findChild<QTabWidget *>("interviewPrepCompanyTabs");
            QVERIFY(filter && badge && tabs);
            QVERIFY(tabs->count() >= 5);
            QVERIFY(badge->text().contains("practiced"));
            filter->setText("binary tree");
            filter->clear();
        }
    }

    // ---------------------------------------------------- recruiter's pages
    void recruiterPageAndStageChange() {
        DataStore store(":memory:");
        store.setActor(kRecruiter);
        Company recruiter("Accenture", kRecruiter, "", "", "Open");
        Ctx ctx{ &store, &recruiter, [](const QString &) {}, [](bool) {} };

        QScopedPointer<RecruiterPage> suite(new RecruiterPage(ctx));
        realize(suite.data());
        QVERIFY(descendants(suite.data()) > 40);
        auto *roster = suite->findChild<QTableWidget *>("recruiterCandidateRoster");
        QVERIFY(roster);
        QVERIFY(suite->findChild<QWidget *>("talentPoolRoster"));
        QVERIFY(suite->findChild<QWidget *>("candidateSourcingFilters"));
        QVERIFY(suite->findChild<QWidget *>("recruiterAnalytics"));
        QVERIFY(suite->findChild<QComboBox *>("recruiterRoleFilter"));

        int expectedApplicants = 0;
        for (const Application &application : store.applications())
            if (application.company == "Accenture") ++expectedApplicants;
        auto *appliedCount = suite->findChild<QLabel *>("recruiterFunnelAppliedCount");
        QVERIFY(appliedCount);
        QCOMPARE(appliedCount->text(), QString("%1 / %1").arg(expectedApplicants));
        QVERIFY(suite->findChild<QProgressBar *>("recruiterFunnelOffer"));
        QCOMPARE(roster->rowCount(), expectedApplicants);
        auto *selectAll = suite->findChild<QPushButton *>("recruiterSelectAll");
        auto *clearSelection = suite->findChild<QPushButton *>("recruiterClearSelection");
        auto *selectionCount = suite->findChild<QLabel *>("recruiterSelectionCount");
        QVERIFY(selectAll && clearSelection && selectionCount);
        selectAll->click();
        QCOMPARE(selectionCount->text(), QString("%1 selected").arg(expectedApplicants));
        clearSelection->click();
        QCOMPARE(selectionCount->text(), QString("0 selected"));

        suite->focusSection("Analytics & Reports");
        QCoreApplication::processEvents();
        const int analyticsPosition = suite->verticalScrollBar()->value();
        suite->focusSection("Candidate Sourcing");
        QCoreApplication::processEvents();
        QVERIFY(suite->verticalScrollBar()->value() >= analyticsPosition);

        QScopedPointer<CalendarPage> calendar(new CalendarPage(ctx));
        realize(calendar.data());

        // recruiters move their own applications and only their own
        QVERIFY(store.updateApplicationStatus("Rahul Sharma", "Accenture",
                                              "Technology Consultant", "Interview"));
        QVERIFY(!store.updateApplicationStatus("Sneha Patel", "Google",
                                               "Software Engineer", "Rejected"));
    }

    // ------------------------------------------------------- resume studio
    void resumeStudioScoresAndRenders() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        DataStore store(":memory:");
        store.setActor(kStudent);
        const auto record = store.findStudent(kStudent);
        QVERIFY(record);
        Student student(*record);
        Ctx ctx{ &store, &student, [](const QString &) {}, [](bool) {} };

        QScopedPointer<ResumeStudioPage> studio(new ResumeStudioPage(ctx, directory.path()));
        realize(studio.data(), 1360, 820);
        {
            studio->grab().save("C:/Users/Prachi Tiwari/OneDrive/Desktop/oops_pbl_finalized/PlaceBridge_v3.0/PlaceBridge/docs/screenshots/resume-studio.png");
        }
        auto *score = studio->findChild<QLabel *>("resumeScore");
        auto *bar = studio->findChild<QProgressBar *>("resumeScoreBar");
        auto *hint = studio->findChild<QLabel *>("resumeScoreHint");
        QVERIFY(score && bar && hint);
        QVERIFY2(score->text().contains('%'), qPrintable(score->text()));
        QVERIFY(bar->value() >= 0 && bar->value() <= 100);

        // an empty resume scores low and names something to fix
        ResumeData empty;
        const ResumeScore low = ResumeScorer::evaluate(empty);
        QVERIFY(low.percent < 20);
        QVERIFY(!low.missing.isEmpty());

        // a complete one scores full and has nothing left to say
        ResumeData full;
        full.fullName = "Jordan Student";
        full.email = "jordan@example.edu";
        full.phone = "+91 90000 00000";
        full.location = "Pune";
        full.github = "https://github.com/jordan";
        full.objective = "Final-year computer science student looking for a backend internship.";
        full.technicalSkills = "C++, Qt, SQL, Python";
        full.education.append({ "Example University", "B.Tech", "Computer Science", "2027", "8.7", {}, {}, {} });
        full.projects.append({ "Study Planner", {}, {}, {}, {}, "Plans revision schedules.", "Qt", {} });
        full.certifications.append({ "Azure Fundamentals", {}, {}, {}, {}, {}, {}, {} });
        full.achievements.append({ "Hackathon winner", {}, {}, {}, {}, {}, {}, {} });
        const ResumeScore high = ResumeScorer::evaluate(full);
        QCOMPARE(high.percent, 100);
        QVERIFY(high.missing.isEmpty());

        // every template renders, escapes input and stays distinct
        QString previous;
        for (const QString &name : QStringList{ "Modern", "Classic", "Minimal" }) {
            full.templateName = name;
            const QString html = ResumeDocumentRenderer::html(full);
            QVERIFY2(html.contains("Jordan Student"), qPrintable(name));
            QVERIFY2(html.contains("Study Planner"), qPrintable(name));
            QVERIFY2(!html.contains("<script>"), qPrintable(name));
            QVERIFY2(html != previous, qPrintable(name + " must differ from the previous template"));
            previous = html;
        }

        const QString pdf = directory.filePath("resume.pdf");
        QCOMPARE(ResumePdfExporter::exportFile(pdf, full), QString());
        QFile written(pdf);
        QVERIFY(written.open(QIODevice::ReadOnly));
        QCOMPARE(written.read(5), QByteArray("%PDF-"));
    }

    // -------------------------------------------------------------- search
    void searchIsPermissionAware() {
        DataStore store(":memory:");
        store.setActor(kAdmin);
        SearchDialog adminSearch(&store);
        auto *input = adminSearch.findChild<QLineEdit *>();
        QVERIFY(input);
        input->setText("Sneha");
        QTRY_VERIFY(adminSearch.findChild<QListWidget *>()->count() > 0);

        store.setActor(kStudent);
        const auto hits = GlobalSearch::run(store, "Sneha");
        for (const SearchHit &hit : hits)
            QVERIFY2(hit.kind != "Student", "a student must not find other students");
    }

    // --------------------------------------------------------- login screen
    void loginScreenSignsInEveryRole() {
        DataStore store(":memory:");
        LoginPage page(&store);
        realize(&page, 1280, 860);
        QTest::mouseClick(page.findChild<QPushButton *>("landingLogin"), Qt::LeftButton);

        auto *email = page.findChild<QLineEdit *>("loginEmail");
        auto *password = page.findChild<QLineEdit *>("loginPassword");
        auto *submit = page.findChild<QPushButton *>("loginSubmit");
        QVERIFY(email && password && submit);
        QSignalSpy authenticated(&page, &LoginPage::authenticated);

        struct Account { const char *role; const char *email; const char *password; };
        const QVector<Account> accounts = {
            { "role_student", kStudent, "student123" },
            { "role_recruiter", kRecruiter, "recruit123" },
            { "role_admin", kAdmin, "admin123" }
        };
        for (const Account &account : accounts) {
            auto *roleButton = page.findChild<QPushButton *>(account.role);
            QVERIFY2(roleButton, account.role);
            QTest::mouseClick(roleButton, Qt::LeftButton);
            email->setText(QString::fromLatin1(account.email));
            password->setText(QString::fromLatin1(account.password));
            QTest::mouseClick(submit, Qt::LeftButton);
        }
        QCOMPARE(authenticated.count(), accounts.size());
    }
};

QTEST_MAIN(PageTests)
#include "test_pages.moc"
