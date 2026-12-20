#ifndef RECRUITER_PAGE_H
#define RECRUITER_PAGE_H

#include "theme.h"
#include "context.h"
#include "dialogs.h"
#include "SystemServices.h"
#include <QClipboard>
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
    QLabel *selectionCountLabel = nullptr;
    QBoxLayout *mainColumns = nullptr;
    QComboBox *roleSelector = nullptr;
    QComboBox *branchSelector = nullptr;
    QComboBox *bulkActionSelector = nullptr;
    QPushButton *applyBulkButton = nullptr;
    QPushButton *resetFiltersButton = nullptr;
    QHash<QString, QPushButton *> filterChips;
    QHash<QString, QLabel *> metricValues;
    QVector<QLabel *> funnelCounts;
    QVector<QProgressBar *> funnelBars;
    QTableWidget *rosterTable = nullptr;
    QVector<Application> visibleRosterApplications;
    QSet<QString> selectedApplicationKeys;
    QWidget *rightColumn = nullptr;
    QVBoxLayout *rightColumnLayout = nullptr;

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
        return selectedRole;
    }

    static QString applicationKey(const Application &application) {
        return application.student + QLatin1Char('\x1f') +
               Application::driveKey(application.company, application.role);
    }

    QVector<Application> filteredApplications(bool applyScreenFilter = true) const {
        QHash<QString, Student> studentByName;
        QHash<QString, double> cgpaByName;
        for (const Student &student : ctx.store->students()) {
            studentByName.insert(student.getName(), student);
            cgpaByName.insert(student.getName(), student.cgpaValue());
        }
        QVector<Application> rows;
        for (const Application &application : ctx.store->applications()) {
            if (application.company.compare(company, Qt::CaseInsensitive) != 0 ||
                (!selectedRole.isEmpty() && application.role != selectedRole)) continue;
            const auto candidate = studentByName.constFind(application.student);
            if (candidate == studentByName.cend()) continue;
            if (branchFilter != "All Branches" &&
                normalizeBranchName(candidate->branch()) != branchFilter) continue;
            if (applyScreenFilter && filter == "CGPA 8.0+" && candidate->cgpaValue() < 8.0) continue;
            if (applyScreenFilter && filter == "Test 80+" && candidate->testValue() < 80) continue;
            rows.append(application);
        }
        std::stable_sort(rows.begin(), rows.end(), [&cgpaByName](const Application &a,
                                                                 const Application &b) {
            return cgpaByName.value(a.student, -1.0) > cgpaByName.value(b.student, -1.0);
        });
        return rows;
    }

    QVector<Application> selectedApplications() const {
        QVector<Application> selected;
        for (const Application &application : visibleRosterApplications)
            if (selectedApplicationKeys.contains(applicationKey(application)))
                selected.append(application);
        return selected;
    }

    QWidget *kpiCard(const QString &value, const QString &title, const QString &sub,
                     const QString &pillText, const QString &pillTone) {
        auto *c = glassCard("recruiterStatCard");
        auto *v = Theme::vbox(c, 18, 6);
        auto *top = new QHBoxLayout;
        top->setSpacing(8);
        auto *val = Theme::label(value, "statValue");
        const QString metricName = title == "Total Applicants" ? "recruiterMetricApplicants"
            : title == "Shortlisted" ? "recruiterMetricShortlisted"
            : title == "Interviews Scheduled" ? "recruiterMetricInterviews"
            : "recruiterMetricOffers";
        val->setObjectName(metricName);
        metricValues.insert(title, val);
        auto *badge = Theme::pill(pillText, pillTone);
        top->addWidget(val, 1);
        top->addWidget(badge, 0, Qt::AlignVCenter);
        v->addLayout(top);
        v->addWidget(Theme::label(title, "h3"));
        v->addWidget(Theme::label(sub, "muted", nullptr, true));
        return c;
    }

    void build() {
        const auto events = ctx.store->events();
        const auto myDrives = ctx.store->drives();
        const auto students = ctx.store->students();
        QSet<QString> branches;
        for (const Student &s : students)
            if (!s.branch().trimmed().isEmpty()) branches.insert(normalizeBranchName(s.branch()));

        QVector<Company> companyDriveList;
        for (const Company &d : myDrives) {
            if (d.getName() == company) {
                companyDriveList.append(d);
                if (!companyRoles.contains(d.getJobRole())) companyRoles.append(d.getJobRole());
            }
        }

        const FunnelMetrics metrics = funnelMetrics();
        int todayPanels = 0;
        const QDate today = QDate::currentDate();
        for (const Event &e : events) {
            if (e.company == company && e.type == "Interview" && e.date == today &&
                e.state.compare("Cancelled", Qt::CaseInsensitive) != 0) ++todayPanels;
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
        stats->addWidget(kpiCard(QString::number(metrics.applied), "Total Applicants", "Applications in the current view",
                                 QString("%1 role%2").arg(companyDriveList.size())
                                     .arg(companyDriveList.size() == 1 ? "" : "s"),
                                 "success"));
        stats->addWidget(kpiCard(QString::number(metrics.shortlisted), "Shortlisted", "Shortlisted or further along",
                                 metrics.applied > 0
                                     ? QString("%1% rate").arg(qRound(100.0 * metrics.shortlisted / metrics.applied))
                                     : QStringLiteral("Screening"),
                                 "info"));
        stats->addWidget(kpiCard(QString::number(metrics.interviewed), "Interviews Scheduled",
                                 "Candidates at interview stage or later",
                                 QString("%1 panel%2 today").arg(todayPanels)
                                     .arg(todayPanels == 1 ? "" : "s"), "warning"));
        stats->addWidget(kpiCard(QString::number(metrics.offers), "Offers Extended",
                                 "Offers issued across the current view",
                                 "Recruiter workflow", "success"));
        lay->addWidget(stats);
        lay->addWidget(pipelineAnalyticsCard());

        // Filter chip bar + role & branch selectors
        auto *filterBar = new QHBoxLayout;
        filterBar->setSpacing(8);
        auto *filterGroup = new QButtonGroup(this);
        filterGroup->setExclusive(true);
        for (const QString &f : QStringList{ "All", "CGPA 8.0+", "Test 80+" }) {
            auto *chip = Theme::button(f, "chip");
            chip->setObjectName("recruiterFilter_" +
                                QString(f).remove(' ').replace('+', 'p'));
            chip->setMinimumHeight(34);
            chip->setCheckable(true);
            chip->setChecked(f == "All");
            filterGroup->addButton(chip);
            filterChips.insert(f, chip);
            filterBar->addWidget(chip);
            QObject::connect(chip, &QPushButton::clicked, this, [this, f]() {
                filter = f;
                selectedApplicationKeys.clear();
                refreshRoster();
            });
        }
        roleSelector = new QComboBox;
        roleSelector->setObjectName("recruiterRoleFilter");
        roleSelector->addItem("All Roles", QString());
        for (const QString &roleName : companyRoles) roleSelector->addItem(roleName, roleName);
        roleSelector->setMinimumHeight(34);
        connect(roleSelector, &QComboBox::currentIndexChanged, this, [this]() {
            selectedRole = roleSelector->currentData().toString();
            selectedApplicationKeys.clear();
            refreshRoster();
        });
        filterBar->addWidget(roleSelector);

        branchSelector = new QComboBox;
        branchSelector->setObjectName("recruiterBranchFilter");
        branchSelector->addItem("All Branches");
        QStringList branchNames = branches.values();
        branchNames.sort(Qt::CaseInsensitive);
        for (const QString &b : branchNames) branchSelector->addItem(b);
        branchSelector->setMinimumHeight(34);
        connect(branchSelector, &QComboBox::currentTextChanged, this, [this](const QString &b) {
            branchFilter = b;
            selectedApplicationKeys.clear();
            refreshRoster();
        });
        filterBar->addWidget(branchSelector);

        resetFiltersButton = Theme::button("Reset Filters", "soft");
        resetFiltersButton->setObjectName("recruiterResetFilters");
        connect(resetFiltersButton, &QPushButton::clicked, this, [this]() { resetFilters(); });
        filterBar->addWidget(resetFiltersButton);
        filterSummaryLabel = Theme::label("", "muted");
        filterBar->addWidget(filterSummaryLabel);
        filterBar->addStretch(1);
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

        rightColumn = new QWidget;
        rightColumnLayout = new QVBoxLayout(rightColumn);
        rightColumnLayout->setContentsMargins(0, 0, 0, 0);
        rightColumnLayout->setSpacing(16);
        rightColumnLayout->addWidget(scheduleCard(events));
        rightColumnLayout->addWidget(driveDetailsCard(companyDriveList));
        rightColumnLayout->addWidget(miniCalendarCard(events, companyDriveList));
        rightColumnLayout->addStretch(1);

        mainColumns->addWidget(rosterHost, 7);
        mainColumns->addWidget(rightColumn, 3);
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
        const QVector<Application> current = filteredApplications();
        metrics.applied = current.size();
        for (const Application &application : current) {
            if (application.stage() >= 1) ++metrics.shortlisted;
            if (application.stage() >= 2) ++metrics.interviewed;
            if (application.stage() >= 3) ++metrics.offers;
        }
        return metrics;
    }

    void refreshMetrics() {
        const FunnelMetrics metrics = funnelMetrics();
        const QVector<int> counts = { metrics.applied, metrics.shortlisted,
                                      metrics.interviewed, metrics.offers };
        const QStringList labels = { "Total Applicants", "Shortlisted",
                                     "Interviews Scheduled", "Offers Extended" };
        for (int i = 0; i < labels.size(); ++i)
            if (metricValues.contains(labels[i]))
                metricValues[labels[i]]->setText(QString::number(counts[i]));
        for (int i = 0; i < funnelCounts.size() && i < counts.size(); ++i) {
            const int percent = metrics.applied == 0 ? 0
                : qRound(100.0 * counts[i] / metrics.applied);
            funnelCounts[i]->setText(QString("%1 / %2").arg(counts[i]).arg(metrics.applied));
            funnelBars[i]->setValue(percent);
        }
    }

    void refreshFilterSummary() {
        const QVector<Application> base = filteredApplications(false);
        const QStringList filters = { "All", "CGPA 8.0+", "Test 80+" };
        const QString activeFilter = filter;
        for (const QString &name : filters) {
            filter = name;
            const int count = filteredApplications().size();
            auto button = filterChips.value(name, nullptr);
            if (button) {
                button->setText(QString("%1 (%2)").arg(name).arg(count));
                button->setChecked(name == activeFilter);
            }
        }
        filter = activeFilter;
        QStringList active;
        if (filter != "All") active.append(filter);
        if (branchFilter != "All Branches") active.append(branchFilter);
        if (!selectedRole.isEmpty()) active.append(selectedRole);
        filterSummaryLabel->setText(active.isEmpty()
            ? QString("%1 application%2").arg(base.size()).arg(base.size() == 1 ? "" : "s")
            : QString("%1 application%2 shown of %3 · %4")
                .arg(filteredApplications().size())
                .arg(filteredApplications().size() == 1 ? "" : "s")
                .arg(base.size()).arg(active.join(" · ")));
        resetFiltersButton->setEnabled(!active.isEmpty());
    }

    void refreshSelectionControls() {
        const int selected = selectedApplications().size();
        if (selectionCountLabel)
            selectionCountLabel->setText(QString("%1 selected").arg(selected));
        if (applyBulkButton) applyBulkButton->setEnabled(selected > 0);
    }

    void resetFilters() {
        filter = "All";
        branchFilter = "All Branches";
        selectedRole.clear();
        selectedApplicationKeys.clear();
        if (roleSelector) {
            const QSignalBlocker blocker(roleSelector);
            roleSelector->setCurrentIndex(0);
        }
        if (branchSelector) {
            const QSignalBlocker blocker(branchSelector);
            branchSelector->setCurrentIndex(0);
        }
        refreshRoster();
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
            funnelCounts.append(count);
            funnelBars.append(progress);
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
        const Company drive = dialog.drive();
        if (!ctx.store->addDrive(drive)) {
            QMessageBox::warning(this, "Job role not posted",
                "The drive could not be saved. Check its date, package, and required fields.");
            return;
        }
        if (!companyRoles.contains(drive.getJobRole())) {
            companyRoles.append(drive.getJobRole());
            companyRoles.sort(Qt::CaseInsensitive);
            if (roleSelector) roleSelector->addItem(drive.getJobRole(), drive.getJobRole());
        }
        refreshRoster();
        refreshSidePanels();
        Theme::toast(this, "Job role submitted for placement-office approval.");
    }

    void openScheduleInterviewDialog() {
        openScheduleInterviewDialog({}, {});
    }

    void refreshSidePanels() {
        if (!rightColumnLayout) return;
        Theme::clearLayout(rightColumnLayout);
        const auto events = ctx.store->events();
        QVector<Company> drives;
        for (const Company &drive : ctx.store->drives())
            if (drive.getName().compare(company, Qt::CaseInsensitive) == 0)
                drives.append(drive);
        rightColumnLayout->addWidget(scheduleCard(events));
        rightColumnLayout->addWidget(driveDetailsCard(drives));
        rightColumnLayout->addWidget(miniCalendarCard(events, drives));
        rightColumnLayout->addStretch(1);
    }

    void openScheduleInterviewDialog(const QString &presetEmail, const QString &presetRole) {
        const QVector<Application> selected = selectedApplications();
        QVector<Application> candidates;
        for (const Application &application : filteredApplications()) {
            if (application.stage() < 1 || application.stage() >= 3) continue;
            if (!selected.isEmpty() &&
                !selectedApplicationKeys.contains(applicationKey(application))) continue;
            if (!presetRole.isEmpty() && application.role != presetRole) continue;
            if (!presetEmail.isEmpty()) {
                bool matches = false;
                for (const Student &student : ctx.store->students())
                    if (student.getName().compare(application.student, Qt::CaseInsensitive) == 0 &&
                        student.getEmail().compare(presetEmail, Qt::CaseInsensitive) == 0)
                        matches = true;
                if (!matches) continue;
            }
            candidates.append(application);
        }
        if (candidates.isEmpty()) {
            QMessageBox::information(this, "No candidates ready",
                "Only candidates with an active application who have passed screening can be scheduled.");
            return;
        }

        QDialog dialog(this);
        dialog.setWindowTitle("Schedule Candidate Interview");
        dialog.setModal(true);
        dialog.setMinimumWidth(540);
        auto *layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(26, 22, 26, 20);
        layout->setSpacing(14);
        layout->addWidget(Theme::label("Schedule Interview", "h2"));
        layout->addWidget(Theme::label(
            "Candidate, panel, and drive conflicts are checked before the schedule is saved.",
            "muted", nullptr, true));

        auto *form = new QFormLayout;
        auto *candidateBox = new QComboBox;
        for (int i = 0; i < candidates.size(); ++i) {
            const Application &application = candidates[i];
            candidateBox->addItem(application.student + " — " + application.role,
                                  i);
        }
        auto *stageBox = new QComboBox;
        stageBox->addItems({ "Technical", "HR", "Final" });
        auto *dateEdit = new QDateEdit(QDate::currentDate().addDays(1));
        dateEdit->setCalendarPopup(true);
        dateEdit->setDisplayFormat("dd MMM yyyy");
        auto *timeEdit = new QTimeEdit(QTime(10, 0));
        timeEdit->setDisplayFormat("HH:mm");
        auto *duration = new QSpinBox;
        duration->setRange(15, 480);
        duration->setSuffix(" minutes");
        duration->setValue(60);
        auto *modeBox = new QComboBox;
        modeBox->addItems({ "Online", "Offline" });
        auto *panelEdit = new QLineEdit;
        panelEdit->setPlaceholderText("e.g. Engineering Panel A");
        auto *conflictLabel = Theme::label("", "muted", nullptr, true);
        conflictLabel->setWordWrap(true);
        form->addRow("Candidate / role", candidateBox);
        form->addRow("Interview stage", stageBox);
        form->addRow("Date", dateEdit);
        form->addRow("Start time", timeEdit);
        form->addRow("Duration", duration);
        form->addRow("Mode", modeBox);
        form->addRow("Interview panel", panelEdit);
        layout->addLayout(form);
        layout->addWidget(conflictLabel);
        auto *buttons = new QHBoxLayout;
        buttons->addStretch();
        auto *cancel = Theme::button("Cancel", "soft");
        auto *save = Theme::button("Confirm Schedule", "primary");
        buttons->addWidget(cancel);
        buttons->addWidget(save);
        layout->addLayout(buttons);

        auto makeEvent = [&]() {
            const int index = candidateBox->currentData().toInt();
            const Application application = candidates.value(index);
            Event event;
            event.date = dateEdit->date();
            event.time = timeEdit->time().toString("HH:mm");
            event.title = "Interview: " + application.student;
            event.type = "Interview";
            event.detail = application.role + " · " + stageBox->currentText() +
                           " · " + modeBox->currentText() + " · Panel: " + panelEdit->text().trimmed();
            event.company = company;
            event.state = "Confirmed";
            for (const Student &student : ctx.store->students())
                if (student.getName().compare(application.student, Qt::CaseInsensitive) == 0) {
                    event.candidateEmail = student.getEmail();
                    break;
                }
            event.role = application.role;
            event.interviewStage = stageBox->currentText();
            event.mode = modeBox->currentText();
            event.panel = panelEdit->text().trimmed();
            event.durationMinutes = duration->value();
            return event;
        };
        auto validate = [&]() {
            const QString reason = ctx.store->interviewConflictReason(makeEvent());
            const bool valid = reason.isEmpty();
            conflictLabel->setText(valid
                ? QStringLiteral("No conflicts detected; candidate requirements are satisfied.")
                : reason);
            conflictLabel->setProperty("tone", valid ? "success" : "error");
            save->setEnabled(valid);
        };
        connect(candidateBox, &QComboBox::currentIndexChanged, &dialog, validate);
        connect(stageBox, &QComboBox::currentIndexChanged, &dialog, validate);
        connect(dateEdit, &QDateEdit::dateChanged, &dialog, validate);
        connect(timeEdit, &QTimeEdit::timeChanged, &dialog, validate);
        connect(duration, &QSpinBox::valueChanged, &dialog, validate);
        connect(modeBox, &QComboBox::currentIndexChanged, &dialog, validate);
        connect(panelEdit, &QLineEdit::textChanged, &dialog, validate);
        connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(save, &QPushButton::clicked, &dialog, [&]() {
            const Event event = makeEvent();
            const QString reason = ctx.store->interviewConflictReason(event);
            if (!reason.isEmpty()) {
                conflictLabel->setText(reason);
                save->setEnabled(false);
                return;
            }
            const auto response = QMessageBox::question(&dialog, "Confirm interview",
                "Schedule " + event.interviewStage + " for " + event.title.mid(11) +
                " on " + event.date.toString("dd MMM yyyy") + " at " + event.time + "?",
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
            if (response != QMessageBox::Yes) return;
            if (!ctx.store->addEvent(event)) {
                const QString detail = ctx.store->lastError();
                QMessageBox::warning(&dialog, "Interview not scheduled",
                    detail.isEmpty() ? "The interview could not be saved. Recheck the candidate and schedule."
                                      : detail);
                return;
            }
            dialog.accept();
        });
        validate();
        if (dialog.exec() == QDialog::Accepted) {
            refreshRoster();
            refreshSidePanels();
            Theme::toast(this, "Interview schedule saved.");
        }
    }

    void showApplicationHistory(const Application &application) {
        const auto history = ctx.store->applicationHistory(application.student,
                                                            application.company,
                                                            application.role);
        QDialog dialog(this);
        dialog.setWindowTitle("Application History");
        dialog.setMinimumSize(620, 360);
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(Theme::label(application.student + " · " + application.role, "h2"));
        auto *table = Theme::table({ "DATE", "STATUS", "DETAILS", "ACTOR" });
        table->setRowCount(history.size());
        for (int row = 0; row < history.size(); ++row) {
            const ApplicationHistory &entry = history[row];
            Theme::setText(table, row, 0, entry.changedAt.isValid()
                ? entry.changedAt.toLocalTime().toString("dd MMM yyyy HH:mm") : "—");
            Theme::setText(table, row, 1, entry.status, true);
            Theme::setText(table, row, 2, entry.details);
            Theme::setText(table, row, 3, entry.actor);
        }
        Theme::fitTable(table);
        layout->addWidget(table, 1);
        auto *close = Theme::button("Close", "soft");
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        auto *buttons = new QHBoxLayout;
        buttons->addStretch();
        buttons->addWidget(close);
        layout->addLayout(buttons);
        dialog.exec();
    }

    void rejectApplication(const Application &application) {
        if (QMessageBox::question(this, "Reject application",
                "Reject " + application.student + " for " + application.role + "?",
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
            return;
        if (!ctx.store->transitionApplicationStatus(application.student, company,
                                                      application.role, "Rejected")) {
            QMessageBox::warning(this, "Application not rejected",
                "This application cannot be rejected from its current stage.");
            return;
        }
        selectedApplicationKeys.remove(applicationKey(application));
        refreshRoster();
        refreshSidePanels();
        Theme::toast(this, application.student + "'s application was rejected.");
    }

    void applyBulkStageAction() {
        const QVector<Application> selected = selectedApplications();
        const QString action = bulkActionSelector ? bulkActionSelector->currentData().toString() : QString();
        if (selected.isEmpty() || action.isEmpty()) {
            QMessageBox::information(this, "Select an action",
                "Select one or more applications and choose a stage action.");
            return;
        }
        if (action == "Offer") {
            openOfferRolloutDialog(selected);
            return;
        }
        const QString actionName = action == "Rejected" ? "reject" : "move to " + action;
        if (QMessageBox::question(this, "Confirm bulk update",
                QString("%1 application%2 will be %3. Continue?")
                    .arg(selected.size()).arg(selected.size() == 1 ? "" : "s").arg(actionName),
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
            return;
        if (!ctx.store->transitionApplications(selected, action)) {
            QMessageBox::warning(this, "Applications not updated",
                "No changes were made. One or more applications may not be eligible for this transition.");
            return;
        }
        selectedApplicationKeys.clear();
        refreshRoster();
        refreshSidePanels();
        Theme::toast(this, QString("%1 application%2 updated.")
            .arg(selected.size()).arg(selected.size() == 1 ? "" : "s"));
    }

    void openOfferRolloutDialog(const QVector<Application> &selected) {
        if (selected.isEmpty()) return;
        QHash<QString, Student> studentByName;
        for (const Student &student : ctx.store->students())
            studentByName.insert(student.getName(), student);
        const QVector<Application> allApplications = ctx.store->applications();
        QHash<QString, int> selectedBranchCounts;
        QHash<QString, int> existingOfferCounts;
        QHash<QString, int> branchQuotas;
        QHash<QString, QString> branchLabels;
        QStringList lines;
        QStringList blockers;
        for (const Application &application : selected) {
            const auto student = studentByName.constFind(application.student);
            const auto drive = ctx.store->findDrive(application.company, application.role);
            if (student == studentByName.cend() || !drive) {
                blockers.append(application.student + ": candidate or job role unavailable.");
                continue;
            }
            const QString key = Application::driveKey(application.company, application.role) +
                                QLatin1Char('\x1e') + student->branch().toCaseFolded();
            branchLabels.insert(key, application.role + " · " + student->branch());
            branchQuotas.insert(key, drive->branchQuotaFor(student->branch()));
            ++selectedBranchCounts[key];
            const QStringList reasons = ctx.store->offerEligibilityReasons(
                student->getEmail(), application.company, application.role);
            if (!reasons.isEmpty())
                blockers.append(application.student + ": " + reasons.join(" "));
            lines.append(QString("%1 — %2 — %3")
                .arg(application.student, application.role, drive->getPackageOffer()));
        }
        for (const Application &application : allApplications) {
            if (application.stage() < 3 ||
                application.offerDecision.compare("Declined", Qt::CaseInsensitive) == 0) continue;
            const auto student = studentByName.constFind(application.student);
            if (student == studentByName.cend()) continue;
            const QString key = Application::driveKey(application.company, application.role) +
                                QLatin1Char('\x1e') + student->branch().toCaseFolded();
            ++existingOfferCounts[key];
        }
        for (auto it = selectedBranchCounts.cbegin(); it != selectedBranchCounts.cend(); ++it) {
            const int quota = branchQuotas.value(it.key(), -1);
            const int remaining = quota < 0 ? -1 : qMax(0, quota - existingOfferCounts.value(it.key()));
            if (quota >= 0 && it.value() > remaining)
                blockers.append(QString("%1: %2 seat(s) remain, %3 selected.")
                    .arg(branchLabels.value(it.key())).arg(remaining).arg(it.value()));
        }

        QDialog dialog(this);
        dialog.setWindowTitle("Offer Rollout Preview");
        dialog.setMinimumSize(620, 460);
        auto *layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(26, 22, 26, 20);
        layout->setSpacing(12);
        layout->addWidget(Theme::label("Offer Rollout Preview", "h2"));
        auto *preview = new QPlainTextEdit;
        preview->setReadOnly(true);
        QString content = "Selected candidates\n" + lines.join('\n') +
                          "\n\nBranch distribution and seats remaining\n";
        for (auto it = selectedBranchCounts.cbegin(); it != selectedBranchCounts.cend(); ++it) {
            const int quota = branchQuotas.value(it.key(), -1);
            const int remaining = quota < 0 ? -1 : qMax(0, quota - existingOfferCounts.value(it.key()));
            content += QString("%1: %2 selected · %3\n")
                .arg(branchLabels.value(it.key())).arg(it.value())
                .arg(remaining < 0 ? QStringLiteral("no quota configured")
                                   : QString::number(remaining) + " seat(s) remain");
        }
        content += "\nValidation\n";
        content += blockers.isEmpty() ? "All selected candidates pass offer-stage checks."
                                      : blockers.join('\n');
        preview->setPlainText(content);
        layout->addWidget(preview, 1);
        auto *buttons = new QHBoxLayout;
        buttons->addStretch();
        auto *cancel = Theme::button("Close", "soft");
        auto *extend = Theme::button("Confirm Offer Rollout", "primary");
        extend->setEnabled(blockers.isEmpty());
        buttons->addWidget(cancel);
        buttons->addWidget(extend);
        layout->addLayout(buttons);
        connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(extend, &QPushButton::clicked, &dialog, [&]() {
            const auto response = QMessageBox::question(&dialog, "Confirm offer rollout",
                QString("Extend offers to %1 selected candidate(s)? This will record the offer status and CTC.")
                    .arg(selected.size()),
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
            if (response != QMessageBox::Yes) return;
            if (!ctx.store->extendOffers(selected)) {
                QMessageBox::warning(&dialog, "Offer rollout not saved",
                    "No offers were extended. The application stage, approval, eligibility, or branch quota may have changed.");
                return;
            }
            dialog.accept();
        });
        if (dialog.exec() == QDialog::Accepted) {
            selectedApplicationKeys.clear();
            refreshRoster();
            refreshSidePanels();
            Theme::toast(this, "Offer rollout recorded.");
        }
    }

    void refreshRoster() {
        Theme::clearLayout(rosterLay);
        visibleRosterApplications = filteredApplications();
        QHash<QString, Student> studentByName;
        const auto students = ctx.store->students();
        for (const Student &student : students) studentByName.insert(student.getName(), student);
        refreshFilterSummary();
        refreshMetrics();

        auto *rosterCard = glassCard();
        rosterCard->setObjectName("talentPoolRoster");
        auto *rosterV = Theme::vbox(rosterCard, 18, 12);
        rosterV->addWidget(Theme::sectionHead("Candidate Roster",
            QString("%1 application%2 match current filters")
                .arg(visibleRosterApplications.size())
                .arg(visibleRosterApplications.size() == 1 ? "" : "s")));

        auto *selectionControls = new QWidget;
        auto *selectionBar = new QHBoxLayout(selectionControls);
        selectionBar->setContentsMargins(0, 0, 0, 0);
        selectionBar->setSpacing(8);
        auto *selectAll = Theme::button("Select All", "soft");
        selectAll->setObjectName("recruiterSelectAll");
        auto *clearSelection = Theme::button("Clear Selection", "ghost");
        clearSelection->setObjectName("recruiterClearSelection");
        selectionCountLabel = Theme::label("0 selected", "muted");
        selectionCountLabel->setObjectName("recruiterSelectionCount");
        bulkActionSelector = new QComboBox;
        bulkActionSelector->setObjectName("recruiterBulkStageAction");
        bulkActionSelector->addItem("Choose stage action", QString());
        bulkActionSelector->addItem("Shortlist", "Shortlisted");
        bulkActionSelector->addItem("Move to Interview", "Interview");
        bulkActionSelector->addItem("Offer rollout preview", "Offer");
        bulkActionSelector->addItem("Reject", "Rejected");
        applyBulkButton = Theme::button("Apply to Selection", "primary");
        applyBulkButton->setObjectName("recruiterApplyBulkStage");
        applyBulkButton->setEnabled(false);
        selectionBar->addWidget(selectAll);
        selectionBar->addWidget(clearSelection);
        selectionBar->addWidget(selectionCountLabel, 1);
        selectionBar->addWidget(bulkActionSelector);
        selectionBar->addWidget(applyBulkButton);
        rosterV->addWidget(selectionControls);

        rosterTable = Theme::table({ "", "CANDIDATE", "JOB ROLE", "BRANCH",
                                     "CGPA", "ONLINE TEST", "STAGE", "ACTIONS" });
        rosterTable->setObjectName("recruiterCandidateRoster");
        rosterTable->setRowCount(visibleRosterApplications.size());
        rosterTable->verticalHeader()->setDefaultSectionSize(58);
        QSet<QString> comparedCandidates;
        QVector<Student> comparisonCandidates;
        for (int i = 0; i < visibleRosterApplications.size(); ++i) {
            const Application application = visibleRosterApplications[i];
            const auto candidate = studentByName.constFind(application.student);
            if (candidate == studentByName.cend()) continue;
            const Student s = candidate.value();
            const QString key = applicationKey(application);
            auto *checkCell = new QWidget;
            auto *checkLayout = new QHBoxLayout(checkCell);
            checkLayout->setContentsMargins(0, 0, 0, 0);
            checkLayout->setAlignment(Qt::AlignCenter);
            auto *check = new QCheckBox;
            check->setObjectName(QString("recruiterCandidateSelect_%1").arg(i));
            check->setChecked(selectedApplicationKeys.contains(key));
            checkLayout->addWidget(check);
            rosterTable->setCellWidget(i, 0, checkCell);
            connect(check, &QCheckBox::toggled, this, [this, key](bool checked) {
                if (checked) selectedApplicationKeys.insert(key);
                else selectedApplicationKeys.remove(key);
                refreshSelectionControls();
            });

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
            rosterTable->setCellWidget(i, 1, who);
            Theme::setText(rosterTable, i, 2, application.role, true);
            Theme::setText(rosterTable, i, 3, normalizeBranchName(s.branch()));
            Theme::setText(rosterTable, i, 4,
                s.cgpaValue() >= 0 ? s.getCgpa() + " / 10.0" : "—", true);
            Theme::setText(rosterTable, i, 5,
                s.testValue() >= 0 ? QString("%1 / 100").arg(s.testValue()) : QStringLiteral("Not taken"), true);
            const QString stageName = application.stage() < 0 ? "Rejected"
                : application.stage() >= 3 ? "Offer Extended"
                : application.stage() == 2 ? "Interview"
                : application.stage() == 1 ? "Shortlisted" : "Applied";
            rosterTable->setCellWidget(i, 6, Theme::statusPill(stageName));

            if (!comparedCandidates.contains(s.getEmail())) {
                comparedCandidates.insert(s.getEmail());
                comparisonCandidates.append(s);
            }
            auto *advance = Theme::button(application.stage() == 0 ? "Shortlist"
                : application.stage() == 1 ? "Interview"
                : application.stage() == 2 ? "Offer Preview" : stageName,
                application.stage() >= 3 || application.stage() < 0 ? "soft" : "primary");
            advance->setEnabled(application.stage() >= 0 && application.stage() < 3);
            connect(advance, &QPushButton::clicked, this, [this, application]() {
                if (application.stage() == 2) {
                    openOfferRolloutDialog({ application });
                    return;
                }
                const QString next = application.stage() == 0 ? "Shortlisted" : "Interview";
                if (!ctx.store->transitionApplicationStatus(application.student, company,
                                                             application.role, next)) {
                    QMessageBox::warning(this, "Stage not updated",
                        "This application has changed or cannot move to that stage.");
                    return;
                }
                selectedApplicationKeys.remove(applicationKey(application));
                refreshRoster();
                Theme::toast(this, application.student + " moved to " + next);
            });
            auto *more = Theme::button("More", "soft");
            auto *menu = new QMenu(more);
            QAction *viewResume = menu->addAction("View candidate profile");
            QAction *viewHistory = menu->addAction("Application history");
            menu->addSeparator();
            QAction *reject = menu->addAction("Reject application");
            more->setMenu(menu);
            connect(viewResume, &QAction::triggered, this, [this, s]() {
                StudentInfoDialog dialog(s, ctx.store->applications(), this);
                dialog.exec();
            });
            connect(viewHistory, &QAction::triggered, this, [this, application]() {
                showApplicationHistory(application);
            });
            connect(reject, &QAction::triggered, this, [this, application]() {
                rejectApplication(application);
            });
            rosterTable->setCellWidget(i, 7, Theme::cellRow({ advance, more }, 5));
        }
        Theme::fitTable(rosterTable);
        rosterV->addWidget(rosterTable);
        rosterLay->addWidget(rosterCard);
        rosterLay->addWidget(kanbanCard(visibleRosterApplications));
        if (comparisonCandidates.size() >= 2)
            rosterLay->addWidget(comparisonCard(comparisonCandidates[0], comparisonCandidates[1]));
        connect(selectAll, &QPushButton::clicked, this, [this]() {
            for (int row = 0; row < rosterTable->rowCount(); ++row)
                if (auto *cell = rosterTable->cellWidget(row, 0))
                    if (auto *check = cell->findChild<QCheckBox *>()) check->setChecked(true);
        });
        connect(clearSelection, &QPushButton::clicked, this, [this]() {
            selectedApplicationKeys.clear();
            for (int row = 0; row < rosterTable->rowCount(); ++row)
                if (auto *cell = rosterTable->cellWidget(row, 0))
                    if (auto *check = cell->findChild<QCheckBox *>()) check->setChecked(false);
            refreshSelectionControls();
        });
        connect(applyBulkButton, &QPushButton::clicked, this, [this]() { applyBulkStageAction(); });
        refreshSelectionControls();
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

        for (int stageIndex = 0; stageIndex < stages.size(); ++stageIndex) {
            const QString stage = stages[stageIndex];
            auto *column = new QFrame;
            column->setObjectName("recruiterKanbanCol");
            column->setAttribute(Qt::WA_StyledBackground, true);
            auto *columnLayout = Theme::vbox(column, 12, 8);
            int count = 0;
            for (const Application &application : applications) {
                if (application.stage() != stageIndex)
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
                auto *advance = Theme::button(stageIndex == 0 ? "Shortlist"
                    : stageIndex == 1 ? "Interview"
                    : stageIndex == 2 ? "Offer Preview" : "Offer", "soft");
                advance->setEnabled(stageIndex < 3);
                connect(advance, &QPushButton::clicked, this, [this, application, stageIndex]() {
                    if (stageIndex == 2) {
                        openOfferRolloutDialog({ application });
                        return;
                    }
                    const QString next = stageIndex == 0 ? "Shortlisted" : "Interview";
                    if (!ctx.store->transitionApplicationStatus(application.student, company,
                                                                 application.role, next)) {
                        QMessageBox::warning(this, "Stage not updated",
                            "This application has changed or cannot move to that stage.");
                        return;
                    }
                    refreshRoster();
                    Theme::toast(this, application.student + " moved to " + next);
                });
                auto *score = Theme::button("Scorecard", "soft");
                score->setEnabled(stageIndex == 2);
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
            t->addWidget(Theme::label(e.date.toString("dd MMM yyyy") + " · " + e.detail,
                                      "muted", nullptr, true));
            row->addLayout(t, 1);
            row->addWidget(Theme::statusPill(e.state), 0, Qt::AlignVCenter);
            if (!e.candidateEmail.isEmpty() && e.state.compare("Completed", Qt::CaseInsensitive) != 0 &&
                e.state.compare("Cancelled", Qt::CaseInsensitive) != 0) {
                auto *actions = Theme::button("Update", "soft");
                auto *menu = new QMenu(actions);
                QAction *completed = menu->addAction("Mark completed");
                QAction *cancelled = menu->addAction("Cancel interview");
                actions->setMenu(menu);
                connect(completed, &QAction::triggered, this, [this, e]() {
                    if (!ctx.store->updateInterviewEventState(e.id, "Completed")) {
                        QMessageBox::warning(this, "Interview not updated",
                            "The interview could not be marked complete.");
                        return;
                    }
                    refreshRoster();
                    refreshSidePanels();
                });
                connect(cancelled, &QAction::triggered, this, [this, e]() {
                    if (!ctx.store->updateInterviewEventState(e.id, "Cancelled")) {
                        QMessageBox::warning(this, "Interview not cancelled",
                            "The interview could not be cancelled.");
                        return;
                    }
                    refreshRoster();
                    refreshSidePanels();
                });
                row->addWidget(actions, 0, Qt::AlignVCenter);
            }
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
        v->addWidget(Theme::sectionHead("Company Drives", QString(), postLink));

        if (drives.isEmpty()) {
            v->addWidget(Theme::label("No active drive posted yet.", "muted", nullptr, true));
            return c;
        }
        const QDate today = QDate::currentDate();
        QVector<Company> ordered = drives;
        std::stable_sort(ordered.begin(), ordered.end(), [this, today](const Company &a, const Company &b) {
            if (a.getJobRole() == selectedRole && b.getJobRole() != selectedRole) return true;
            if (b.getJobRole() == selectedRole && a.getJobRole() != selectedRole) return false;
            const auto priority = [today](const Company &drive) {
                if (!drive.date().isValid()) return 3;
                if (drive.date() == today) return 0;
                if (drive.date() > today) return 1;
                return 2;
            };
            const int aPriority = priority(a);
            const int bPriority = priority(b);
            if (aPriority != bPriority) return aPriority < bPriority;
            if (aPriority == 2) return a.date() > b.date();
            if (aPriority == 3) return a.getJobRole() < b.getJobRole();
            return a.date() < b.date();
        });
        for (const Company &drive : ordered) {
            const QDate driveDate = drive.date();
            const QString dateState = !driveDate.isValid() ? QStringLiteral("Date unavailable")
                : driveDate < today ? QStringLiteral("Past")
                : driveDate == today ? QStringLiteral("Ongoing") : QStringLiteral("Upcoming");
            auto *row = new QFrame;
            row->setObjectName("recruiterDriveSummary");
            row->setAttribute(Qt::WA_StyledBackground, true);
            auto *rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(12, 10, 12, 10);
            rowLayout->setSpacing(10);
            auto *details = new QVBoxLayout;
            details->setSpacing(3);
            details->addWidget(Theme::label(drive.getJobRole(), "h3", nullptr, true));
            const QString ctc = drive.getPackageOffer().isEmpty()
                ? Fmt::lpa(drive.lpa()) : drive.getPackageOffer();
            details->addWidget(Theme::label(ctc + " · " + Fmt::dateLong(driveDate) +
                " · Deadline " + (drive.applicationDeadlineDate().isValid()
                    ? Fmt::dateLong(drive.applicationDeadlineDate()) : QStringLiteral("not configured")),
                "muted", nullptr, true));
            QStringList criteria;
            if (drive.minCgpaValue() > 0) criteria.append("CGPA " + drive.getMinCgpa() + "+");
            criteria.append("Backlogs " + (drive.getMaxBacklogs() < 0
                ? QStringLiteral("any") : QString::number(drive.getMaxBacklogs()) + " max"));
            if (drive.getMinTestScore() >= 0)
                criteria.append(QString("Test %1+").arg(drive.getMinTestScore()));
            details->addWidget(Theme::label(criteria.join(" · "), "muted", nullptr, true));
            rowLayout->addLayout(details, 1);
            auto *badges = new QVBoxLayout;
            badges->setSpacing(5);
            badges->addWidget(Theme::statusPill(dateState), 0, Qt::AlignRight);
            if (!drive.isApproved())
                badges->addWidget(Theme::pill("Pending approval", "warning"), 0, Qt::AlignRight);
            rowLayout->addLayout(badges);
            v->addWidget(row);
        }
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

    QVector<Application> exportApplications() const {
        const QVector<Application> selected = selectedApplications();
        if (!selected.isEmpty()) return selected;
        return visibleRosterApplications;
    }

    QVector<Application> emailShortlistApplications() const {
        const QVector<Application> selected = selectedApplications();
        if (!selected.isEmpty()) return selected;
        QVector<Application> shortlist;
        for (const Application &application : visibleRosterApplications)
            if (application.stage() >= 1) shortlist.append(application);
        return shortlist;
    }

    QHash<QString, Student> studentsByName() const {
        QHash<QString, Student> result;
        for (const Student &student : ctx.store->students())
            result.insert(student.getName(), student);
        return result;
    }

    QString shortlistEmailBody(const QVector<Application> &applications) const {
        const auto students = studentsByName();
        QString body = "Hello,\n\nShortlist for " + company + ":\n\n";
        for (const Application &application : applications) {
            const auto student = students.constFind(application.student);
            if (student == students.cend()) continue;
            body += QString("- %1 <%2> | %3 | %4 | CGPA %5 | Test %6 | %7\n")
                .arg(student->getName(), student->getEmail(), student->branch(),
                     application.role, student->getCgpa(),
                     student->testValue() >= 0 ? QString::number(student->testValue()) : "Not taken",
                     application.status);
        }
        body += "\nRegards,\n" + company + " Campus Hiring";
        return body;
    }

    void exportShortlist() {
        const QVector<Application> shortlist = exportApplications();
        if (shortlist.isEmpty()) {
            QMessageBox::information(this, "No candidates to export",
                "No applications match the current filters.");
            return;
        }
        const auto students = studentsByName();
        QString csv = Theme::csvLine({ "Name", "E-mail", "Roll No", "Role", "Branch", "CGPA",
                                       "Test score", "Backlogs", "Application status",
                                       "Applied date", "Offer CTC" });
        for (const Application &application : shortlist) {
            const auto student = students.constFind(application.student);
            if (student == students.cend()) continue;
            csv += Theme::csvLine({ student->getName(), student->getEmail(), student->getRollNo(),
                application.role, student->branch(), student->getCgpa(), student->getTestScore(),
                QString::number(student->getBacklogs()), application.status,
                application.appliedAt, application.offerCtc });
        }
        Theme::saveTextFile(this, "Export shortlist", "shortlist.csv", "CSV files (*.csv)", csv);
    }

    void emailShortlist() {
        const QVector<Application> shortlist = emailShortlistApplications();
        if (shortlist.isEmpty()) {
            QMessageBox::information(this, "No shortlist to share",
                "Select applications, or apply filters that include shortlisted candidates.");
            return;
        }
        QDialog dialog(this);
        dialog.setWindowTitle("Prepare Shortlist E-mail");
        dialog.setMinimumWidth(520);
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(Theme::label("Prepare E-mail Draft", "h2"));
        layout->addWidget(Theme::label(
            "This creates a local draft; it does not send an e-mail.", "muted", nullptr, true));
        auto *form = new QFormLayout;
        auto *to = new QLineEdit;
        auto *subject = new QLineEdit(company + " shortlist (" +
                                      QString::number(shortlist.size()) + ")");
        auto *body = new QTextEdit;
        body->setPlainText(shortlistEmailBody(shortlist));
        form->addRow("To", to);
        form->addRow("Subject", subject);
        form->addRow("Body", body);
        layout->addLayout(form);
        auto *copy = Theme::button("Copy Draft", "soft");
        auto *save = Theme::button("Save as .eml", "primary");
        auto *close = Theme::button("Close", "soft");
        auto *buttons = new QHBoxLayout;
        buttons->addStretch();
        buttons->addWidget(copy);
        buttons->addWidget(close);
        buttons->addWidget(save);
        layout->addLayout(buttons);
        connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(copy, &QPushButton::clicked, &dialog, [&]() {
            QApplication::clipboard()->setText("Subject: " + subject->text() +
                                               "\n\n" + body->toPlainText());
            Theme::toast(this, "E-mail draft copied to clipboard.");
        });
        connect(save, &QPushButton::clicked, &dialog, [&]() {
            const QString emailError = Validator::emailError(to->text());
            if (!emailError.isEmpty()) {
                QMessageBox::warning(&dialog, "Invalid recipient", emailError);
                return;
            }
            const QString path = QFileDialog::getSaveFileName(this, "Save e-mail draft",
                QDir::homePath() + "/shortlist.eml", "E-mail message (*.eml)");
            if (path.isEmpty()) return;
            QString error;
            if (!MockMailTransport::saveDraft(path, to->text(), subject->text(),
                                              body->toPlainText(), &error)) {
                QMessageBox::critical(&dialog, "Save failed", error);
                return;
            }
            Theme::toast(this, "E-mail draft saved locally.");
            dialog.accept();
        });
        dialog.exec();
    }
};

#endif // RECRUITER_PAGE_H
