#ifndef RECRUITER_PAGE_H
#define RECRUITER_PAGE_H

#include "theme.h"
#include "context.h"
#include "dialogs.h"
#include "SystemServices.h"
#include <QSet>
#include <algorithm>

// Recruiter workspace for the signed-in Company: KPI cards, filterable
// candidate roster with persistent Shortlist, Kanban board, side-by-side
// comparison, interview schedule, drive details, and mini calendar.
class RecruiterPage : public Theme::Page {
    Ctx ctx;
    QString company;
    QString filter = "All";
    QString branchFilter = "All Branches";
    QString selectedRole;
    QStringList companyRoles;
    QWidget *rosterHost = nullptr;
    QVBoxLayout *rosterLay = nullptr;
    QLabel *filterSummaryLabel = nullptr;
    QBoxLayout *mainColumns = nullptr;

public:
    explicit RecruiterPage(const Ctx &c) : ctx(c) {
        setObjectName("recruiterPortalPage");
        if (body) body->setObjectName("recruiterPortalBody");
        company = ctx.user ? ctx.user->getName() : QString();
        build();
    }

    void focusSection(const QString &section) {
        QString targetName;
        if (section == "Talent Pool") targetName = "talentPoolRoster";
        else if (section == "Candidate Sourcing") targetName = "candidateSourcingFilters";
        else if (section == "Analytics & Reports") targetName = "recruiterAnalytics";
        else return;

        QWidget *target = findChild<QWidget *>(targetName);
        if (!target) return;
        verticalScrollBar()->setValue(target->mapTo(body, QPoint(0, 0)).y());
        if (section == "Candidate Sourcing") {
            if (auto *roleFilter = findChild<QComboBox *>("recruiterRoleFilter"))
                roleFilter->setFocus(Qt::ShortcutFocusReason);
        }
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        Theme::Page::resizeEvent(event);
        if (mainColumns)
            mainColumns->setDirection(width() < 960
                ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    }

private:
    static QFrame *glassCard(const char *objName = "recruiterGlassCard") {
        auto *f = new QFrame;
        f->setObjectName(QString::fromLatin1(objName));
        f->setAttribute(Qt::WA_StyledBackground, true);
        return f;
    }

    QString firstRole() const {
        if (!selectedRole.isEmpty()) return selectedRole;
        return companyRoles.value(0);
    }

    QWidget *kpiCard(const QString &value, const QString &title, const QString &sub,
                     const QString &pillText, const QString &pillTone) {
        auto *c = glassCard("recruiterStatCard");
        auto *v = Theme::vbox(c, 18, 6);
        auto *top = new QHBoxLayout;
        top->setSpacing(8);
        auto *val = Theme::label(value, "statValue");
        auto *badge = Theme::pill(pillText, pillTone);
        top->addWidget(val, 1);
        top->addWidget(badge, 0, Qt::AlignVCenter);
        v->addLayout(top);
        v->addWidget(Theme::label(title, "h3"));
        v->addWidget(Theme::label(sub, "muted", nullptr, true));
        return c;
    }

    void build() {
        const auto apps = ctx.store->applications();
        const auto events = ctx.store->events();
        const auto myDrives = ctx.store->drives();
        const auto students = ctx.store->students();
        QSet<QString> branches;
        for (const Student &s : students)
            if (!s.branch().trimmed().isEmpty()) branches.insert(s.branch());

        QVector<Company> companyDriveList;
        for (const Company &d : myDrives) {
            if (d.getName() == company) {
                companyDriveList.append(d);
                if (!companyRoles.contains(d.getJobRole())) companyRoles.append(d.getJobRole());
            }
        }

        int total = 0, shortlisted = 0, interviews = 0, offers = 0, acceptedOffers = 0;
        for (const Application &a : apps) {
            if (a.company != company) continue;
            ++total;
            if (a.stage() >= 1) ++shortlisted;
            if (a.stage() >= 3) ++offers;
            if (a.offerDecision == "Accepted") ++acceptedOffers;
        }
        int todayPanels = 0;
        const QDate today = QDate::currentDate();
        for (const Event &e : events) {
            if (e.company == company && e.type == "Interview") {
                ++interviews;
                if (e.date == today) ++todayPanels;
            }
        }

        // Top action strip (right-aligned, matching screenshot)
        auto *actionBar = new QHBoxLayout;
        actionBar->setSpacing(10);
        actionBar->addStretch(1);
        auto *post = Theme::button("+ Post New Job Role", "primary");
        auto *scheduleInterview = Theme::button("Schedule Interview", "soft");
        auto *exp = Theme::button("Export Shortlist", "ghost");
        auto *email = Theme::button("Email Shortlist", "ghost");
        QObject::connect(post, &QPushButton::clicked, this, [this]() { openPostDriveDialog(); });
        QObject::connect(scheduleInterview, &QPushButton::clicked, this, [this]() { openScheduleInterviewDialog(); });
        QObject::connect(exp, &QPushButton::clicked, this, [this]() { exportShortlist(); });
        QObject::connect(email, &QPushButton::clicked, this, [this]() { emailShortlist(); });
        actionBar->addWidget(post);
        actionBar->addWidget(scheduleInterview);
        actionBar->addWidget(exp);
        actionBar->addWidget(email);
        lay->addLayout(actionBar);

        // 4 KPI Cards
        auto *stats = new Theme::ResponsiveGrid(210, 14);
        stats->addWidget(kpiCard(QString::number(total), "Total Applicants", "Applications to your drives",
                                 total > 0 ? QString("%1 active").arg(companyDriveList.size()) : QStringLiteral("Live"),
                                 "success"));
        stats->addWidget(kpiCard(QString::number(shortlisted), "Shortlisted", "Passed screening",
                                 total > 0 ? QString("%1% rate").arg(qRound(100.0 * shortlisted / total)) : QStringLiteral("Screening"),
                                 "info"));
        stats->addWidget(kpiCard(QString::number(interviews), "Interviews Scheduled", "Panels on the calendar",
                                 QString("%1 panels today").arg(todayPanels), "warning"));
        stats->addWidget(kpiCard(QString::number(offers), "Offers Extended", "Letters issued",
                                 QString("%1 accepted").arg(acceptedOffers), "success"));
        lay->addWidget(stats);
        lay->addWidget(pipelineAnalyticsCard());

        // Filter chip bar + role & branch selectors
        auto *filterBar = new QHBoxLayout;
        filterBar->setSpacing(8);
        auto *group = new QButtonGroup(this);
        for (const QString &f : QStringList{ "All", "CGPA 8.0+", "Test 80+" }) {
            auto *chip = Theme::button(f, "chip");
            chip->setMinimumHeight(34);
            chip->setChecked(f == "All");
            group->addButton(chip);
            filterBar->addWidget(chip);
            QObject::connect(chip, &QPushButton::clicked, this, [this, f]() { filter = f; refreshRoster(); });
        }
        auto *driveSelector = new QComboBox;
        driveSelector->setObjectName("recruiterRoleFilter");
        driveSelector->addItem("All Roles", QString());
        for (const QString &roleName : companyRoles) driveSelector->addItem(roleName, roleName);
        if (!companyRoles.isEmpty()) driveSelector->setCurrentIndex(1);
        selectedRole = driveSelector->currentData().toString();
        driveSelector->setMinimumHeight(34);
        connect(driveSelector, &QComboBox::currentIndexChanged, this, [this, driveSelector]() {
            selectedRole = driveSelector->currentData().toString();
            refreshRoster();
        });
        filterBar->addWidget(driveSelector);

        auto *branchSelector = new QComboBox;
        branchSelector->addItem("All Branches");
        for (const QString &b : branches) branchSelector->addItem(b);
        branchSelector->setMinimumHeight(34);
        connect(branchSelector, &QComboBox::currentTextChanged, this, [this](const QString &b) {
            branchFilter = b;
            refreshRoster();
        });
        filterBar->addWidget(branchSelector);

        filterBar->addStretch(1);
        filterSummaryLabel = Theme::label("", "muted");
        filterBar->addWidget(filterSummaryLabel);
        auto *filterWidget = new QWidget;
        filterWidget->setObjectName("candidateSourcingFilters");
        filterWidget->setLayout(filterBar);
        lay->addWidget(filterWidget);

        // 2-Column Main Workspace (Left: Roster + Kanban + Comparison | Right: Interview Schedule + Drive Details + Mini Calendar)
        mainColumns = new QBoxLayout(QBoxLayout::LeftToRight);
        mainColumns->setSpacing(16);

        rosterHost = new QWidget;
        rosterLay = new QVBoxLayout(rosterHost);
        rosterLay->setContentsMargins(0, 0, 0, 0);
        rosterLay->setSpacing(16);

        auto *rightCol = new QWidget;
        auto *rightLay = new QVBoxLayout(rightCol);
        rightLay->setContentsMargins(0, 0, 0, 0);
        rightLay->setSpacing(16);
        rightLay->addWidget(scheduleCard(events));
        rightLay->addWidget(driveDetailsCard(companyDriveList));
        rightLay->addWidget(miniCalendarCard(events, companyDriveList));
        rightLay->addStretch(1);

        mainColumns->addWidget(rosterHost, 7);
        mainColumns->addWidget(rightCol, 3);
        lay->addLayout(mainColumns);
        mainColumns->setDirection(width() < 960 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);

        refreshRoster();
        lay->addStretch();
    }

    struct FunnelMetrics {
        int applied = 0;
        int shortlisted = 0;
        int interviewed = 0;
        int offers = 0;
    };

    FunnelMetrics funnelMetrics() const {
        FunnelMetrics metrics;
        for (const Application &application : ctx.store->applications()) {
            if (application.company != company) continue;
            ++metrics.applied;
            if (application.stage() >= 1) ++metrics.shortlisted;
            if (application.stage() >= 2) ++metrics.interviewed;
            if (application.stage() >= 3) ++metrics.offers;
        }
        return metrics;
    }

    QWidget *pipelineAnalyticsCard() {
        const FunnelMetrics metrics = funnelMetrics();
        const QStringList stages = { "Applied", "Shortlisted", "Interview", "Offer" };
        const QVector<int> counts = { metrics.applied, metrics.shortlisted,
                                      metrics.interviewed, metrics.offers };

        auto *card = glassCard("recruiterAnalytics");
        auto *layout = Theme::vbox(card, 18, 10);
        auto *exportButton = Theme::button("Export pipeline CSV", "link");
        connect(exportButton, &QPushButton::clicked, this, [this]() { exportPipeline(); });
        layout->addWidget(Theme::sectionHead(
            "Recruitment Funnel Analytics", "Applicants reaching each current selection stage.", exportButton));

        for (int i = 0; i < stages.size(); ++i) {
            const int percent = metrics.applied == 0 ? 0 : qRound(100.0 * counts[i] / metrics.applied);
            auto *row = new QHBoxLayout;
            row->setSpacing(10);
            row->addWidget(Theme::label(stages[i], "muted"), 0);
            auto *progress = Theme::bar(percent, "forest");
            progress->setObjectName(QString("recruiterFunnel%1").arg(stages[i]));
            progress->setAccessibleName(stages[i] + " applicants");
            row->addWidget(progress, 1);
            auto *count = Theme::label(QString("%1 / %2").arg(counts[i]).arg(metrics.applied), "value");
            if (i == 0) count->setObjectName("recruiterFunnelAppliedCount");
            row->addWidget(count, 0, Qt::AlignRight);
            layout->addLayout(row);
        }
        return card;
    }

    void exportPipeline() {
        const FunnelMetrics metrics = funnelMetrics();
        const QStringList stages = { "Applied", "Shortlisted", "Interview", "Offer" };
        const QVector<int> counts = { metrics.applied, metrics.shortlisted,
                                      metrics.interviewed, metrics.offers };
        QString csv = Theme::csvLine({ "Stage", "Applicants", "Conversion from applications" });
        for (int i = 0; i < stages.size(); ++i) {
            const int percent = metrics.applied == 0 ? 0 : qRound(100.0 * counts[i] / metrics.applied);
            csv += Theme::csvLine({ stages[i], QString::number(counts[i]), QString("%1%").arg(percent) });
        }
        Theme::saveTextFile(this, "Export recruiter pipeline", "recruitment-pipeline.csv",
                            "CSV files (*.csv)", csv);
    }

    void openPostDriveDialog() {
        DriveDialog dialog(company, this);
        if (dialog.exec() != QDialog::Accepted) return;
        if (!ctx.store->addDrive(dialog.drive())) {
            QMessageBox::warning(this, "Job role not posted",
                "The drive could not be saved. Check its date, package, and required fields.");
            return;
        }
        Theme::toast(this, "Job role posted; pending placement-office approval");
    }

    void openScheduleInterviewDialog() {
        EventDialog dialog(this, company);
        if (dialog.exec() != QDialog::Accepted) return;
        const Event event = dialog.toEvent();
        const QString conflict = ctx.store->interviewConflictReason(event);
        if (!conflict.isEmpty()) {
            QMessageBox::warning(this, "Interview conflict", conflict);
            return;
        }
        if (!ctx.store->addEvent(event)) {
            QMessageBox::warning(this, "Interview not scheduled",
                "The event could not be saved. Confirm its date and your company permissions.");
            return;
        }
        Theme::toast(this, "Interview scheduled; applicants have been notified");
    }

    void refreshRoster() {
        Theme::clearLayout(rosterLay);
        const auto apps = ctx.store->applications();
        const QString activeRole = firstRole();
        QSet<QString> shortlistedNames;
        for (const Application &a : apps)
            if (a.company == company && (activeRole.isEmpty() || a.role == activeRole) && a.stage() >= 1)
                shortlistedNames.insert(a.student);

        QVector<Student> rows;
        for (const Student &s : ctx.store->students()) {
            if (filter == "CGPA 8.0+" && s.cgpaValue() < 8.0) continue;
            if (filter == "Test 80+" && s.testValue() < 80) continue;
            if (branchFilter != "All Branches" && s.branch() != branchFilter) continue;
            rows.append(s);
        }
        std::sort(rows.begin(), rows.end(), [](const Student &a, const Student &b) {
            return a.cgpaValue() > b.cgpaValue();
        });

        if (filterSummaryLabel)
            filterSummaryLabel->setText(
                QString("Filter: %1 candidate(s) match selected criteria, ranked by CGPA").arg(rows.size()));

        auto *rosterCard = glassCard();
        rosterCard->setObjectName("talentPoolRoster");
        auto *rosterV = Theme::vbox(rosterCard, 18, 12);
        rosterV->addWidget(Theme::sectionHead("Candidate Roster",
            QString("%1 candidates match current screening filters").arg(rows.size())));

        auto *t = Theme::table({ "CANDIDATE", "BRANCH", "CGPA", "ONLINE TEST", "SKILLS", "ACTIONS" });
        t->setRowCount(rows.size());
        t->verticalHeader()->setDefaultSectionSize(58);
        for (int i = 0; i < rows.size(); ++i) {
            const Student s = rows[i];
            auto *who = new QWidget;
            auto *h = new QHBoxLayout(who);
            h->setContentsMargins(6, 4, 6, 4);
            h->setSpacing(10);
            h->addWidget(Theme::logo(s.initials(), i % 2 == 1, 34));
            auto *nm = new QVBoxLayout;
            nm->setSpacing(1);
            nm->addWidget(Theme::label(s.getName(), "h3"));
            nm->addWidget(Theme::label(s.getRollNo().isEmpty() ? s.getEmail() : "Roll No: " + s.getRollNo(), "muted"));
            h->addLayout(nm);
            h->addStretch();
            t->setCellWidget(i, 0, who);

            Theme::setText(t, i, 1, s.branch());
            Theme::setText(t, i, 2, s.cgpaValue() >= 0 ? s.getCgpa() + " / 10.0" : "—", true);

            auto *testCell = new QWidget;
            auto *testLay = new QHBoxLayout(testCell);
            testLay->setContentsMargins(6, 0, 6, 0);
            testLay->setSpacing(6);
            testLay->addWidget(Theme::label(s.testValue() >= 0 ? QString("%1 / 100").arg(s.testValue()) : "—", "value"));
            if (s.testValue() >= 80) testLay->addWidget(Theme::pill("High Score", "success"));
            testLay->addStretch();
            t->setCellWidget(i, 3, testCell);

            auto *skillCell = new QWidget;
            auto *skillLay = new QHBoxLayout(skillCell);
            skillLay->setContentsMargins(4, 0, 4, 0);
            skillLay->setSpacing(4);
            for (const QString &sk : s.skillList().mid(0, 3))
                skillLay->addWidget(Theme::label(sk, "skill"));
            skillLay->addStretch();
            t->setCellWidget(i, 4, skillCell);

            QPushButton *act;
            const QString role = activeRole;
            if (shortlistedNames.contains(s.getName())) {
                act = Theme::button("Shortlisted ✓", "done");
                act->setEnabled(false);
            } else {
                act = Theme::button("+ Shortlist", "primary");
                act->setEnabled(!role.isEmpty());
                QObject::connect(act, &QPushButton::clicked, this, [this, s]() {
                    const QString r = firstRole();
                    if (r.isEmpty() || !ctx.store->shortlistCandidate(s.getEmail(), company, r)) {
                        QMessageBox::warning(this, "Candidate not shortlisted",
                            "Only a candidate who applied to one of your drives can be shortlisted.");
                        return;
                    }
                    Theme::toast(this, s.getName() + " shortlisted");
                });
            }
            auto *resume = Theme::button("View Resume", "soft");
            QObject::connect(resume, &QPushButton::clicked, this, [this, s, apps]() {
                StudentInfoDialog dlg(s, apps, this);
                dlg.exec();
            });
            auto *sched = Theme::button("Schedule", "ghost");
            QObject::connect(sched, &QPushButton::clicked, this, [this]() { openScheduleInterviewDialog(); });
            t->setCellWidget(i, 5, Theme::cellRow({ act, resume, sched }, 4));
        }
        Theme::fitTable(t);
        rosterV->addWidget(t);
        rosterLay->addWidget(rosterCard);

        rosterLay->addWidget(kanbanCard(apps));
        if (rows.size() >= 2) rosterLay->addWidget(comparisonCard(rows[0], rows[1]));
    }

    QWidget *kanbanCard(const QVector<Application> &applications) {
        auto *card = glassCard();
        auto *layout = Theme::vbox(card, 18, 12);
        layout->addWidget(Theme::sectionHead("Hiring Kanban Board",
            "Move candidates seamlessly through your recruitment stages."));
        auto *columns = new Theme::ResponsiveGrid(195, 12);
        const QStringList stages = { "Applied", "Shortlisted", "Interview", "Offer" };
        QHash<QString, QString> cgpaByStudent;
        for (const Student &s : ctx.store->students()) cgpaByStudent.insert(s.getName(), s.getCgpa());

        for (const QString &stage : stages) {
            auto *column = new QFrame;
            column->setObjectName("recruiterKanbanCol");
            column->setAttribute(Qt::WA_StyledBackground, true);
            auto *columnLayout = Theme::vbox(column, 12, 8);
            int count = 0;
            for (const Application &application : applications) {
                if (application.company != company || application.status.compare(stage, Qt::CaseInsensitive) != 0)
                    continue;
                ++count;
                auto *candidate = new QFrame;
                candidate->setObjectName("recruiterKanbanCard");
                candidate->setAttribute(Qt::WA_StyledBackground, true);
                auto *candidateLayout = Theme::vbox(candidate, 10, 5);
                candidateLayout->addWidget(Theme::label(application.student, "h3"));
                const QString cgpa = cgpaByStudent.value(application.student);
                candidateLayout->addWidget(Theme::label(
                    cgpa.isEmpty() ? application.role : QString("%1 CGPA · %2").arg(cgpa, application.role),
                    "muted", nullptr, true));
                auto *actions = new QHBoxLayout;
                actions->setSpacing(6);
                auto *advance = new QComboBox;
                advance->addItems(stages + QStringList{ "Rejected" });
                advance->setCurrentText(stage);
                connect(advance, &QComboBox::currentTextChanged, this,
                    [this, application, stage](const QString &next) {
                        if (next == stage) return;
                        if (!ctx.store->updateApplicationStatus(application.student, application.company,
                                                                application.role, next))
                            QMessageBox::warning(this, "Stage not updated",
                                "The application stage could not be changed.");
                    });
                auto *score = Theme::button("Scorecard", "soft");
                score->setEnabled(stage == "Interview");
                connect(score, &QPushButton::clicked, this, [this, application]() {
                    bool ok = false;
                    const QString value = QInputDialog::getMultiLineText(
                        this, "Interview scorecard",
                        "Enter interviewer notes and scores:", application.scorecard, &ok);
                    if (!ok) return;
                    if (!ctx.store->saveInterviewScorecard(application.student, application.company,
                                                           application.role, value))
                        QMessageBox::warning(this, "Scorecard not saved",
                            "Scorecards must contain notes and require an active application.");
                });
                actions->addWidget(advance, 1);
                actions->addWidget(score);
                candidateLayout->addLayout(actions);
                columnLayout->addWidget(candidate);
            }
            auto *colHead = new QHBoxLayout;
            colHead->addWidget(Theme::label(QString("%1 (%2)").arg(stage).arg(count), "h3"), 1);
            columnLayout->insertLayout(0, colHead);
            columnLayout->addStretch();
            columns->addWidget(column);
        }
        layout->addWidget(columns);
        return card;
    }

    QWidget *comparisonCard(const Student &a, const Student &b) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 18, 12);
        v->addWidget(Theme::sectionHead("Candidate Comparison", "Top two candidates in the current view, side by side."));
        auto *row = new QHBoxLayout;
        row->setSpacing(14);
        for (const Student *s : { &a, &b }) {
            auto *box = new QFrame;
            box->setObjectName("recruiterSubRow");
            box->setAttribute(Qt::WA_StyledBackground, true);
            auto *bv = Theme::vbox(box, 14, 6);
            auto *top = new QHBoxLayout;
            top->addWidget(Theme::logo(s->initials(), s == &a, 38));
            auto *nm = new QVBoxLayout;
            nm->setSpacing(1);
            nm->addWidget(Theme::label(s->getName(), "h3"));
            nm->addWidget(Theme::label(s->branch(), "muted"));
            top->addLayout(nm, 1);
            bv->addLayout(top);
            bv->addWidget(Theme::label(QString("CGPA %1   ·   Test %2")
                .arg(s->getCgpa(), s->testValue() >= 0 ? QString::number(s->testValue()) : "—"), "value"));
            bv->addWidget(Theme::label(s->skillList().join(", "), "muted", nullptr, true));
            row->addWidget(box, 1);
        }
        v->addLayout(row);
        return c;
    }

    QWidget *scheduleCard(const QVector<Event> &events) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 18, 12);
        auto *addBtn = Theme::button("+ Schedule", "link");
        QObject::connect(addBtn, &QPushButton::clicked, this, [this]() { openScheduleInterviewDialog(); });
        v->addWidget(Theme::sectionHead("Interview Schedule", "Panels booked for " + company, addBtn));
        int n = 0;
        for (const Event &e : events) {
            if (e.company != company || e.type != "Interview") continue;
            ++n;
            auto *sub = new QFrame;
            sub->setObjectName("recruiterSubRow");
            sub->setAttribute(Qt::WA_StyledBackground, true);
            auto *row = new QHBoxLayout(sub);
            row->setContentsMargins(12, 10, 12, 10);
            row->setSpacing(10);
            auto *datePill = new QLabel(e.date.toString("dd\nMMM").toUpper());
            datePill->setAlignment(Qt::AlignCenter);
            datePill->setFixedSize(42, 40);
            datePill->setStyleSheet(
                "background:rgba(16,185,129,26); color:#5EEAD4; border:1px solid rgba(45,212,191,72);"
                "border-radius:8px; font-size:10px; font-weight:800;");
            row->addWidget(datePill);
            auto *t = new QVBoxLayout;
            t->setSpacing(1);
            QString who = e.title;
            who.remove("Interview: ");
            t->addWidget(Theme::label(e.time.isEmpty() ? who : (e.time + " · " + who), "h3", nullptr, true));
            t->addWidget(Theme::label(e.detail, "muted", nullptr, true));
            row->addLayout(t, 1);
            row->addWidget(Theme::statusPill(e.state), 0, Qt::AlignVCenter);
            v->addWidget(sub);
        }
        if (n == 0) v->addWidget(Theme::label("No interviews scheduled yet.", "muted", nullptr, true));
        return c;
    }

    QWidget *driveDetailsCard(const QVector<Company> &drives) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 18, 10);
        auto *postLink = Theme::button("+ New Drive", "link");
        QObject::connect(postLink, &QPushButton::clicked, this, [this]() { openPostDriveDialog(); });
        v->addWidget(Theme::sectionHead("Drive Details", QString(), postLink));

        if (drives.isEmpty()) {
            v->addWidget(Theme::label("No active drive posted yet.", "muted", nullptr, true));
            return c;
        }
        const Company &d = drives.first();
        v->addWidget(Theme::label("ROLE", "eyebrow"));
        v->addWidget(Theme::label(d.getJobRole(), "h3", nullptr, true));
        auto *grid = new QHBoxLayout;
        grid->setSpacing(14);
        auto addPair = [&](const QString &k, const QString &val) {
            auto *col = new QVBoxLayout;
            col->setSpacing(2);
            col->addWidget(Theme::label(k, "eyebrow"));
            col->addWidget(Theme::label(val, "value"));
            grid->addLayout(col, 1);
        };
        addPair("CTC", d.getPackageOffer().isEmpty() ? Fmt::lpa(d.lpa()) : d.getPackageOffer());
        addPair("DRIVE DATE", Fmt::dateLong(d.date()));
        v->addLayout(grid);

        auto *metaRow = new QHBoxLayout;
        metaRow->setSpacing(6);
        if (d.minCgpaValue() > 0) metaRow->addWidget(Theme::pill("Min CGPA " + d.getMinCgpa(), "info"));
        metaRow->addWidget(Theme::statusPill(d.getDriveStatus()));
        metaRow->addStretch();
        v->addLayout(metaRow);
        return c;
    }

    QWidget *miniCalendarCard(const QVector<Event> &events, const QVector<Company> &drives) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 18, 10);
        auto *openCal = Theme::button("Full Calendar →", "link");
        QObject::connect(openCal, &QPushButton::clicked, this, [this]() {
            if (ctx.navigate) ctx.navigate("Calendar");
        });
        const QDate today = QDate::currentDate();
        v->addWidget(Theme::sectionHead("Recruitment Calendar", today.toString("MMMM yyyy"), openCal));

        QSet<int> markedDays;
        for (const Event &e : events)
            if (e.company == company && e.date.year() == today.year() && e.date.month() == today.month())
                markedDays.insert(e.date.day());
        for (const Company &d : drives)
            if (d.date().year() == today.year() && d.date().month() == today.month())
                markedDays.insert(d.date().day());

        auto *grid = new QGridLayout;
        grid->setSpacing(4);
        const QStringList dows = { "S", "M", "T", "W", "T", "F", "S" };
        for (int col = 0; col < 7; ++col) {
            auto *hdr = Theme::label(dows[col], "eyebrow");
            hdr->setAlignment(Qt::AlignCenter);
            grid->addWidget(hdr, 0, col);
        }
        const QDate first(today.year(), today.month(), 1);
        const int offset = first.dayOfWeek() % 7;
        const int days = today.daysInMonth();
        for (int day = 1; day <= days; ++day) {
            const int cellIndex = offset + day - 1;
            auto *lbl = new QLabel(QString::number(day));
            lbl->setAlignment(Qt::AlignCenter);
            lbl->setFixedHeight(26);
            if (day == today.day()) {
                lbl->setStyleSheet("background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #10B981,stop:1 #2DD4BF);"
                                   "color:#041019; border-radius:6px; font-size:11px; font-weight:800;");
            } else if (markedDays.contains(day)) {
                lbl->setStyleSheet("background:rgba(16,185,129,34); color:#5EEAD4; border:1px solid rgba(45,212,191,85);"
                                   "border-radius:6px; font-size:11px; font-weight:750;");
            } else {
                lbl->setStyleSheet("color:#94A3B8; font-size:11px;");
            }
            grid->addWidget(lbl, 1 + cellIndex / 7, cellIndex % 7);
        }
        v->addLayout(grid);
        return c;
    }

    void exportShortlist() {
        QString out = Theme::csvLine({ "Name", "E-mail", "Branch", "CGPA", "Test score", "Status" });
        const auto apps = ctx.store->applications();
        for (const Student &s : ctx.store->students()) {
            QString applicationStatus;
            for (const Application &application : apps)
                if (application.student == s.getName() && application.company == company &&
                    application.stage() >= 1) {
                    applicationStatus = application.status;
                    break;
                }
            if (!applicationStatus.isEmpty())
                out += Theme::csvLine({ s.getName(), s.getEmail(), s.branch(), s.getCgpa(),
                                        s.getTestScore(), applicationStatus });
        }
        Theme::saveTextFile(this, "Export shortlist", "shortlist.csv", "CSV files (*.csv)", out);
    }

    void emailShortlist() {
        QDialog dialog(this);
        dialog.setWindowTitle("Email shortlist (mock)");
        dialog.setMinimumWidth(520);
        auto *layout = new QVBoxLayout(&dialog);
        auto *form = new QFormLayout;
        auto *to = new QLineEdit;
        auto *subject = new QLineEdit(company + " candidate shortlist");
        auto *body = new QTextEdit;
        body->setPlainText("Hello,\n\nPlease find the shortlisted candidates for " + company +
                           " below.\n\nRegards,\n" + company + " Campus Hiring");
        form->addRow("To", to);
        form->addRow("Subject", subject);
        form->addRow("Body", body);
        layout->addLayout(form);
        auto *save = Theme::button("Save as .eml", "primary");
        auto *close = Theme::button("Close", "soft");
        auto *buttons = new QHBoxLayout;
        buttons->addStretch();
        buttons->addWidget(close);
        buttons->addWidget(save);
        layout->addLayout(buttons);
        connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(save, &QPushButton::clicked, &dialog, [&]() {
            const QString emailError = Validator::emailError(to->text());
            if (!emailError.isEmpty()) {
                QMessageBox::warning(&dialog, "Invalid recipient", emailError);
                return;
            }
            const QString path = QFileDialog::getSaveFileName(this, "Save mock e-mail",
                QDir::homePath() + "/shortlist.eml", "E-mail message (*.eml)");
            if (path.isEmpty()) return;
            QString error;
            if (!MockMailTransport::saveDraft(path, to->text(), subject->text(),
                                              body->toPlainText(), &error)) {
                QMessageBox::critical(&dialog, "Save failed", error);
                return;
            }
            dialog.accept();
        });
        dialog.exec();
    }
};

#endif // RECRUITER_PAGE_H
