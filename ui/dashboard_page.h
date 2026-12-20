#ifndef DASHBOARD_PAGE_H
#define DASHBOARD_PAGE_H

#include "theme.h"
#include "context.h"
#include "dialogs.h"
#include <QFileDialog>
#include <QMenu>
#include <QPdfWriter>
#include <QPrintPreviewDialog>
#include <QPrinter>
#include <QTextDocument>
#include <QtCore/private/qzipwriter_p.h>
#include <algorithm>

class PipelineFlowBar : public QWidget {
    int value;
    int total;
    QColor startColor;
    QColor endColor;

public:
    PipelineFlowBar(int current, int maximum, const QColor &start, const QColor &end,
                    QWidget *parent = nullptr)
        : QWidget(parent), value(current), total(qMax(1, maximum)),
          startColor(start), endColor(end) {
        setFixedHeight(16);
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF track(0, 2, qMax(10.0, width() - 34.0), 12);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 18));
        painter.drawRoundedRect(track, 6, 6);
        const qreal fraction = qBound(0.0, double(value) / total, 1.0);
        if (value > 0) {
            const QRectF fill(track.left(), track.top(),
                              qMax(14.0, track.width() * fraction), track.height());
            QLinearGradient gradient(fill.topLeft(), fill.topRight());
            gradient.setColorAt(0.0, startColor);
            gradient.setColorAt(1.0, endColor);
            painter.setBrush(gradient);
            painter.drawRoundedRect(fill, 6, 6);
        }
        painter.setPen(QColor("#F8FAFC"));
        painter.setFont(QFont(Theme::sans(), 10, QFont::Bold));
        painter.drawText(QRectF(width() - 30.0, 0, 30.0, 16),
                         Qt::AlignRight | Qt::AlignVCenter, QString::number(value));
    }
};

class DashboardPage : public Theme::Page {
    struct Snapshot {
        QVector<Student> students;
        QVector<Company> drives;
        QVector<Application> applications;
    };

    Ctx ctx;
    QComboBox *seasonFilter = nullptr;
    QComboBox *branchFilter = nullptr;
    QComboBox *tierFilter = nullptr;
    QLabel *filterSummary = nullptr;
    QWidget *dashboardBody = nullptr;
    QVBoxLayout *dashboardLayout = nullptr;

public:
    explicit DashboardPage(const Ctx &c) : ctx(c) {
        setObjectName("placementPortalPage");
        if (body) body->setObjectName("placementPortalBody");
        build();
    }

private:
    static QFrame *glassCard(const char *objName = "placementGlassCard") {
        auto *frame = new QFrame;
        frame->setObjectName(QString::fromLatin1(objName));
        frame->setAttribute(Qt::WA_StyledBackground, true);
        return frame;
    }

    static int academicYearStart(const QString &season) {
        const QRegularExpressionMatch match = QRegularExpression(QStringLiteral("(20\\d{2})"))
                                                  .match(season);
        return match.hasMatch() ? match.captured(1).toInt() : 0;
    }

    static bool isInAcademicYear(const QString &dateText, int startYear) {
        if (startYear == 0) return true;
        const QDate date = QDate::fromString(dateText.left(10), Qt::ISODate);
        if (!date.isValid()) return false;
        return (date.year() == startYear && date.month() >= 7) ||
               (date.year() == startYear + 1 && date.month() <= 6);
    }

    static bool isAccepted(const Application &application) {
        return application.offerDecision.compare("Accepted", Qt::CaseInsensitive) == 0 ||
               application.status.compare("Offer Accepted", Qt::CaseInsensitive) == 0;
    }

    static bool isDeclined(const Application &application) {
        return application.offerDecision.compare("Declined", Qt::CaseInsensitive) == 0 ||
               application.status.compare("Offer Declined", Qt::CaseInsensitive) == 0;
    }

    static bool isOffer(const Application &application) {
        return application.stage() >= 3 || isAccepted(application) || isDeclined(application);
    }

    static double packageValue(const QString &text) {
        static const QRegularExpression number(QStringLiteral("(\\d+(?:\\.\\d+)?)"));
        const QRegularExpressionMatch match = number.match(text);
        return match.hasMatch() ? match.captured(1).toDouble() : 0.0;
    }

    static int packageTier(double value) {
        if (value > 12.0) return 3;
        if (value >= 8.0) return 2;
        if (value >= 5.0) return 1;
        return 0;
    }

    bool matchesTier(const Company &drive) const {
        const int selected = tierFilter->currentData().toInt();
        return selected < 0 || packageTier(drive.lpa()) == selected;
    }

    Snapshot snapshot() const {
        Snapshot data;
        const int year = academicYearStart(seasonFilter->currentText());
        const QString branch = branchFilter->currentText();
        const QVector<Student> allStudents = ctx.store->students();
        const QVector<Company> allDrives = ctx.store->drives();
        const QVector<Application> allApplications = ctx.store->applications();
        QSet<QString> studentNames;

        for (const Student &student : allStudents) {
            if (year > 0 && student.getBatchYear() > 0 &&
                student.getBatchYear() != year && student.getBatchYear() != year + 1)
                continue;
            if (branch != "All Branches" && normalizeBranchName(student.branch()) != branch)
                continue;
            data.students.append(student);
            studentNames.insert(student.getName());
        }

        QSet<QString> driveKeys;
        for (const Company &drive : allDrives) {
            if (!isInAcademicYear(drive.getDriveDate(), year) || !matchesTier(drive))
                continue;
            if (branch != "All Branches" && !drive.allowsBranch(branch))
                continue;
            data.drives.append(drive);
            driveKeys.insert(Application::driveKey(drive.getName(), drive.getJobRole()));
        }
        for (const Application &application : allApplications) {
            if (studentNames.contains(application.student) && driveKeys.contains(application.driveKey()))
                data.applications.append(application);
        }
        return data;
    }

    void build() {
        auto *heading = new QHBoxLayout;
        auto *title = new QVBoxLayout;
        title->setSpacing(2);
        title->addWidget(Theme::label("Placement Analytics", "headTitle"));
        title->addWidget(Theme::label(
            "Institutional reporting · recruitment outcomes, compensation and placement progress.",
            "headSub", nullptr, true));
        heading->addLayout(title, 1);
        auto *schedule = Theme::button("Schedule New Drive", "primary");
        connect(schedule, &QPushButton::clicked, this, [this]() {
            DriveDialog dialog(QString(), this);
            if (dialog.exec() == QDialog::Accepted) {
                if (ctx.store->addDrive(dialog.drive())) Theme::toast(this, "Drive scheduled");
                else QMessageBox::warning(this, "Drive not saved",
                                          "The drive could not be saved. Check your permissions and details.");
            }
        });
        auto *exportButton = Theme::button("Export Data ▾", "soft");
        auto *exportMenu = new QMenu(exportButton);
        QAction *csv = exportMenu->addAction("Export CSV");
        QAction *xlsx = exportMenu->addAction("Export XLSX");
        QAction *pdf = exportMenu->addAction("Export PDF Report");
        exportMenu->addSeparator();
        QAction *print = exportMenu->addAction("Print Preview");
        QAction *summary = exportMenu->addAction("Export Summary");
        exportButton->setMenu(exportMenu);
        connect(csv, &QAction::triggered, this, [this]() { exportCsv(); });
        connect(xlsx, &QAction::triggered, this, [this]() { exportXlsx(); });
        connect(pdf, &QAction::triggered, this, [this]() { exportPdf(); });
        connect(print, &QAction::triggered, this, [this]() { printPreview(); });
        connect(summary, &QAction::triggered, this, [this]() { exportSummary(); });
        heading->addWidget(schedule);
        heading->addWidget(exportButton);
        lay->addLayout(heading);

        auto *filters = new Theme::ResponsiveGrid(170, 10);
        seasonFilter = new QComboBox;
        seasonFilter->setObjectName("placementSeasonFilter");
        seasonFilter->addItem("All Academic Years", 0);
        seasonFilter->addItem("2025-26", 2025);
        seasonFilter->addItem("2026-27", 2026);
        branchFilter = new QComboBox;
        branchFilter->setObjectName("placementBranchFilter");
        branchFilter->addItem("All Branches");
        QSet<QString> branches;
        for (const Student &student : ctx.store->students())
            branches.insert(normalizeBranchName(student.branch()));
        QStringList branchNames = branches.values();
        branchNames.sort(Qt::CaseInsensitive);
        branchFilter->addItems(branchNames);
        tierFilter = new QComboBox;
        tierFilter->setObjectName("placementTierFilter");
        tierFilter->addItem("All Drive Tiers", -1);
        tierFilter->addItem("Dream", 2);
        tierFilter->addItem("Super Dream", 3);
        tierFilter->addItem("Standard", 1);
        auto *reset = Theme::button("Reset Filters", "soft");
        reset->setObjectName("placementResetFilters");
        filterSummary = Theme::label("", "muted", nullptr, true);
        filterSummary->setObjectName("placementFilterSummary");
        filters->addWidget(seasonFilter);
        filters->addWidget(branchFilter);
        filters->addWidget(tierFilter);
        filters->addWidget(reset);
        filters->addWidget(filterSummary);
        lay->addWidget(filters);
        connect(seasonFilter, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this]() { refreshDashboard(); });
        connect(branchFilter, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this]() { refreshDashboard(); });
        connect(tierFilter, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this]() { refreshDashboard(); });
        connect(reset, &QPushButton::clicked, this, [this]() {
            seasonFilter->setCurrentIndex(0);
            branchFilter->setCurrentIndex(0);
            tierFilter->setCurrentIndex(0);
        });

        dashboardBody = new QWidget;
        dashboardLayout = new QVBoxLayout(dashboardBody);
        dashboardLayout->setContentsMargins(0, 0, 0, 0);
        dashboardLayout->setSpacing(16);
        lay->addWidget(dashboardBody);
        refreshDashboard();
        connect(ctx.store, &DataStore::changed, this, [this]() {
            const QString selectedBranch = branchFilter->currentText();
            branchFilter->blockSignals(true);
            branchFilter->clear();
            branchFilter->addItem("All Branches");
            QSet<QString> branches;
            for (const Student &student : ctx.store->students())
                branches.insert(normalizeBranchName(student.branch()));
            QStringList branchNames = branches.values();
            branchNames.sort(Qt::CaseInsensitive);
            branchFilter->addItems(branchNames);
            const int index = branchFilter->findText(selectedBranch);
            branchFilter->setCurrentIndex(index >= 0 ? index : 0);
            branchFilter->blockSignals(false);
            refreshDashboard();
        });
    }

    void refreshDashboard() {
        if (!dashboardLayout) return;
        while (QLayoutItem *item = dashboardLayout->takeAt(0)) {
            if (QWidget *widget = item->widget()) widget->deleteLater();
            delete item;
        }
        const Snapshot data = snapshot();
        const int year = academicYearStart(seasonFilter->currentText());
        const int activeFilters = (year > 0 ? 1 : 0) +
            (branchFilter->currentIndex() > 0 ? 1 : 0) +
            (tierFilter->currentData().toInt() >= 0 ? 1 : 0);
        filterSummary->setText(QString("%1 active filter%2 · %3 students · %4 drives")
                                   .arg(activeFilters).arg(activeFilters == 1 ? "" : "s")
                                   .arg(data.students.size()).arg(data.drives.size()));

        QHash<QString, Student> studentByName;
        for (const Student &student : data.students) studentByName.insert(student.getName(), student);
        QHash<QString, Company> driveByKey;
        for (const Company &drive : data.drives)
            driveByKey.insert(Application::driveKey(drive.getName(), drive.getJobRole()), drive);

        QSet<QString> placedNames;
        QSet<QString> shortlistedNames, interviewNames;
        QVector<double> offerPackages;
        int extended = 0, accepted = 0, declined = 0, pending = 0, backouts = 0;
        QHash<QString, int> activeOfferCount;
        QHash<QString, int> offersByCompany;
        for (const Application &application : data.applications) {
            if (application.stage() >= 1) shortlistedNames.insert(application.student);
            if (application.stage() >= 2) interviewNames.insert(application.student);
            if (isOffer(application)) {
                ++extended;
                ++offersByCompany[application.company];
                const auto drive = driveByKey.constFind(application.driveKey());
                const double amount = packageValue(application.offerCtc) > 0
                    ? packageValue(application.offerCtc)
                    : (drive == driveByKey.cend() ? 0.0 : drive->lpa());
                if (amount > 0) offerPackages.append(amount);
                if (isAccepted(application)) {
                    ++accepted;
                    placedNames.insert(application.student);
                } else if (isDeclined(application)) {
                    ++declined;
                } else {
                    ++pending;
                    ++activeOfferCount[application.student];
                }
                if (application.status.contains("backout", Qt::CaseInsensitive))
                    ++backouts;
            }
        }

        QVector<Student> eligibleStudents;
        QHash<QString, QString> eligibilityReasons;
        QVector<Company> openDrives;
        for (const Company &drive : data.drives) {
            if (drive.isApproved() && drive.getDriveStatus() == "Open" &&
                (!drive.applicationDeadlineDate().isValid() ||
                 drive.applicationDeadlineDate() >= QDate::currentDate()))
                openDrives.append(drive);
        }
        for (const Student &student : data.students) {
            if (placedNames.contains(student.getName())) continue;
            const QHash<QString, QString> reasons =
                ctx.store->placementEligibilityForDrives(student.getEmail(), openDrives);
            for (const Company &drive : openDrives) {
                const QString reason =
                    reasons.value(Application::driveKey(drive.getName(), drive.getJobRole()));
                if (!eligibilityReasons.contains(student.getEmail()) && !reason.isEmpty())
                    eligibilityReasons.insert(student.getEmail(), reason);
                if (reason.isEmpty()) {
                    eligibleStudents.append(student);
                    break;
                }
            }
        }

        QVector<double> sortedPackages = offerPackages;
        std::sort(sortedPackages.begin(), sortedPackages.end());
        const double median = sortedPackages.isEmpty() ? 0.0 :
            (sortedPackages.size() % 2
                ? sortedPackages[sortedPackages.size() / 2]
                : (sortedPackages[sortedPackages.size() / 2 - 1] +
                   sortedPackages[sortedPackages.size() / 2]) / 2.0);
        double average = 0.0, highest = 0.0;
        for (double value : offerPackages) {
            average += value;
            highest = qMax(highest, value);
        }
        if (!offerPackages.isEmpty()) average /= offerPackages.size();
        QMap<QString, int> eligibleByBranch;
        for (const Student &student : eligibleStudents)
            ++eligibleByBranch[normalizeBranchName(student.branch())];
        QStringList branchSummary;
        for (auto it = eligibleByBranch.cbegin(); it != eligibleByBranch.cend(); ++it)
            branchSummary << QString("%1 %2").arg(PlacementStats::chartLabel(it.key())).arg(it.value());
        if (branchSummary.size() > 3) branchSummary = branchSummary.mid(0, 3);

        auto *kpis = new Theme::ResponsiveGrid(235, 14);
        const int placementRate = data.students.isEmpty() ? 0 :
            qRound(100.0 * placedNames.size() / data.students.size());
        kpis->addWidget(rateCard(placementRate, placedNames.size(), data.students.size()));
        kpis->addWidget(kpiCard(offerPackages.isEmpty() ? QStringLiteral("—") : Fmt::lpa(median),
            "Median Compensation", offerPackages.isEmpty()
                ? QStringLiteral("No offer compensation records")
                : QString("Average %1 LPA · Highest %2 LPA")
                    .arg(QString::number(average, 'f', 1), QString::number(highest, 'f', 1))));
        kpis->addWidget(offersPerStudentCard(extended, data.students.size()));
        kpis->addWidget(eligibleCard(eligibleStudents.size(), data.students.size(),
                                     branchSummary.join(" · ")));
        dashboardLayout->addWidget(kpis);

        auto *analytics = new Theme::ResponsiveGrid(430, 16);
        analytics->addWidget(branchCard(data.students, placedNames));
        analytics->addWidget(compensationCard(data.drives));
        dashboardLayout->addWidget(analytics);

        auto *pipelineAndPartners = new Theme::ResponsiveGrid(430, 16);
        pipelineAndPartners->addWidget(funnelCard(data, eligibleStudents, shortlistedNames,
                                                   interviewNames, placedNames));
        pipelineAndPartners->addWidget(partnersCard(data, offersByCompany));
        dashboardLayout->addWidget(pipelineAndPartners);

        auto *monitoring = new Theme::ResponsiveGrid(430, 16);
        monitoring->addWidget(offerAnalyticsCard(data.applications, activeOfferCount,
                                                 extended, accepted, declined, pending, backouts));
        monitoring->addWidget(atRiskCard(data, eligibleStudents, placedNames, studentByName,
                                          eligibilityReasons, openDrives.isEmpty()));
        dashboardLayout->addWidget(monitoring);
        dashboardLayout->addWidget(driveTimelineCard(data));
    }

    QWidget *kpiCard(const QString &value, const QString &title, const QString &description) {
        auto *card = glassCard("placementStatCard");
        auto *layout = Theme::vbox(card, 18, 7);
        layout->addWidget(Theme::label(value, "statValue"));
        layout->addWidget(Theme::label(title, "h3"));
        layout->addWidget(Theme::label(description, "muted", nullptr, true));
        return card;
    }

    QWidget *rateCard(int rate, int placed, int total) {
        auto *card = glassCard("placementStatCard");
        auto *row = new QHBoxLayout(card);
        row->setContentsMargins(18, 16, 18, 16);
        row->setSpacing(10);
        auto *copy = new QVBoxLayout;
        copy->setSpacing(4);
        copy->addWidget(Theme::label(QString("%1%").arg(rate), "statValue"));
        copy->addWidget(Theme::label("Overall Placement Rate", "h3"));
        copy->addWidget(Theme::label(QString("%1 of %2 registered students placed")
                                         .arg(placed).arg(total), "muted", nullptr, true));
        row->addLayout(copy, 1);
        row->addWidget(new Theme::RingChart(rate, {}, "accent", 72), 0, Qt::AlignVCenter);
        return card;
    }

    QWidget *offersPerStudentCard(int offers, int students) {
        auto *card = glassCard("placementStatCard");
        auto *layout = Theme::vbox(card, 18, 7);
        layout->addWidget(Theme::label(QString::number(students == 0 ? 0.0 :
            double(offers) / students, 'f', 2), "statValue"));
        layout->addWidget(Theme::label("Offers Per Student", "h3"));
        layout->addWidget(Theme::label(QString("%1 offers across %2 registered students")
            .arg(offers).arg(students), "muted", nullptr, true));
        layout->addWidget(new PipelineFlowBar(offers, qMax(1, students * 2),
                                               QColor("#0E7C66"), QColor("#2DD4BF")));
        return card;
    }

    QWidget *eligibleCard(int eligible, int students, const QString &branchSummary) {
        auto *card = glassCard("placementStatCard");
        auto *layout = Theme::vbox(card, 18, 7);
        layout->addWidget(Theme::label(QString("%1 Students").arg(eligible), "statValue"));
        layout->addWidget(Theme::label("Unplaced Eligible Students", "h3"));
        const QString branches = branchSummary.isEmpty()
            ? QStringLiteral("No qualifying branch records") : branchSummary;
        layout->addWidget(Theme::label(QString("%1% remaining · %2")
            .arg(students == 0 ? 0 : qRound(100.0 * eligible / students))
            .arg(branches), "muted", nullptr, true));
        layout->addWidget(new PipelineFlowBar(eligible, qMax(1, students),
                                               QColor("#0E7C66"), QColor("#2DD4BF")));
        return card;
    }

    QWidget *branchCard(const QVector<Student> &students, const QSet<QString> &placedNames) {
        auto *card = glassCard();
        auto *layout = Theme::vbox(card, 20, 10);
        layout->addWidget(Theme::sectionHead("Placed Students by Branch",
            "Aliases are grouped under normalized branch names."));
        QMap<QString, QPair<int, int>> counts;
        for (const Student &student : students) {
            const QString branch = normalizeBranchName(student.branch());
            ++counts[branch].first;
            if (placedNames.contains(student.getName())) ++counts[branch].second;
        }
        int maximum = 1;
        for (auto it = counts.cbegin(); it != counts.cend(); ++it)
            maximum = qMax(maximum, it.value().second);
        for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
            const int total = it.value().first;
            const int placed = it.value().second;
            const int percent = total == 0 ? 0 : qRound(100.0 * placed / total);
            auto *row = new QHBoxLayout;
            row->setSpacing(8);
            auto *name = Theme::label(it.key(), "muted");
            name->setMinimumWidth(112);
            row->addWidget(name);
            auto *bar = new PipelineFlowBar(placed, maximum, QColor("#0E7C66"), QColor("#2DD4BF"));
            row->addWidget(bar, 1);
            row->addWidget(Theme::label(QString("%1 · %2%").arg(placed).arg(percent), "value"));
            layout->addLayout(row);
        }
        if (counts.isEmpty()) layout->addWidget(Theme::label("No registered students in this view.", "muted"));
        return card;
    }

    QWidget *compensationCard(const QVector<Company> &drives) {
        auto *card = glassCard();
        auto *layout = Theme::vbox(card, 20, 12);
        layout->addWidget(Theme::sectionHead("Compensation Package Brackets",
                                             "Distribution from recorded drive CTC values."));
        int counts[4] = { 0, 0, 0, 0 };
        int pricedDrives = 0;
        const QString labels[] = { "Below 5 LPA", "5–8 LPA · Standard Tier",
                                   "8–12 LPA · Dream Tier", "Above 12 LPA · Super Dream" };
        for (const Company &drive : drives) {
            if (drive.lpa() <= 0) continue;
            ++counts[packageTier(drive.lpa())];
            ++pricedDrives;
        }
        for (int i = 3; i >= 0; --i) {
            const int percent = pricedDrives == 0 ? 0 :
                qRound(100.0 * counts[i] / pricedDrives);
            layout->addWidget(Theme::metricRow(labels[i],
                QString("%1 drive%2").arg(counts[i]).arg(counts[i] == 1 ? "" : "s"),
                QString("%1%").arg(percent), percent, i >= 2 ? "forest" : "amber"));
        }
        if (pricedDrives == 0)
            layout->addWidget(Theme::label("No priced drives match these filters.", "muted"));
        return card;
    }

    void showRecords(const QString &title, const QStringList &records) {
        QDialog dialog(this);
        dialog.setWindowTitle(title);
        dialog.setMinimumSize(520, 360);
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(Theme::label(title, "h2"));
        auto *list = new QListWidget(&dialog);
        list->addItems(records);
        if (records.isEmpty()) list->addItem("No matching records.");
        layout->addWidget(list, 1);
        auto *close = Theme::button("Close", "soft");
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        layout->addWidget(close, 0, Qt::AlignRight);
        dialog.exec();
    }

    QWidget *funnelCard(const Snapshot &data, const QVector<Student> &eligible,
                        const QSet<QString> &shortlisted, const QSet<QString> &interviewed,
                        const QSet<QString> &placed) {
        auto *card = glassCard();
        auto *layout = Theme::vbox(card, 18, 11);
        layout->addWidget(Theme::sectionHead("Placement Funnel",
            "Unique candidates except applications submitted and offers extended."));
        int offers = 0;
        for (const Application &application : data.applications) {
            if (isOffer(application)) ++offers;
        }
        QStringList registeredRecords, eligibleRecords, applicationRecords, shortlistedRecords,
                    interviewRecords, offerRecords, acceptedRecords;
        for (const Student &student : data.students) {
            registeredRecords << QString("%1 · %2 · CGPA %3")
                .arg(student.getName(), normalizeBranchName(student.branch()), student.getCgpa());
            if (placed.contains(student.getName()))
                acceptedRecords << QString("%1 · Offer accepted").arg(student.getName());
        }
        for (const Student &student : eligible)
            eligibleRecords << QString("%1 · %2 · CGPA %3")
                .arg(student.getName(), normalizeBranchName(student.branch()), student.getCgpa());
        for (const Application &application : data.applications) {
            const QString detail = QString("%1 · %2 · %3")
                .arg(application.student, application.company, application.status);
            applicationRecords << detail;
            if (application.stage() >= 1) shortlistedRecords << detail;
            if (application.stage() >= 2) interviewRecords << detail;
            if (isOffer(application)) offerRecords << detail;
        }
        addFunnelRow(layout, "Registered Students", data.students.size(), data.students.size(),
            registeredRecords, QColor("#0E7C66"), QColor("#2DD4BF"));
        addFunnelRow(layout, "Eligible Candidates", eligible.size(), data.students.size(),
            eligibleRecords, QColor("#0E7C66"), QColor("#2DD4BF"));
        addFunnelRow(layout, "Applications Submitted", data.applications.size(),
            qMax(data.students.size(), data.applications.size()), applicationRecords,
            QColor("#0E7C66"), QColor("#2DD4BF"));
        addFunnelRow(layout, "Shortlisted", shortlisted.size(), data.students.size(),
            shortlistedRecords, QColor("#0E7C66"), QColor("#2DD4BF"));
        addFunnelRow(layout, "Interviews", interviewed.size(), data.students.size(),
            interviewRecords, QColor("#0E7C66"), QColor("#2DD4BF"));
        addFunnelRow(layout, "Offers Extended", offers, qMax(1, data.applications.size()),
            offerRecords, QColor("#0E7C66"), QColor("#2DD4BF"));
        addFunnelRow(layout, "Offers Accepted", placed.size(), data.students.size(),
            acceptedRecords, QColor("#10B981"), QColor("#2DD4BF"));
        return card;
    }

    void addFunnelRow(QVBoxLayout *layout, const QString &label, int value, int total,
                      const QStringList &records, const QColor &start, const QColor &end) {
        auto *button = new QPushButton;
        button->setObjectName("placementSubRow");
        button->setCursor(Qt::PointingHandCursor);
        button->setFlat(true);
        auto *row = new QHBoxLayout(button);
        row->setContentsMargins(9, 6, 9, 6);
        row->setSpacing(10);
        auto *name = Theme::label(label, "muted");
        name->setMinimumWidth(145);
        row->addWidget(name);
        row->addWidget(new PipelineFlowBar(value, qMax(1, total), start, end), 1);
        row->addWidget(Theme::label(QString::number(value), "value"));
        connect(button, &QPushButton::clicked, this, [this, label, records]() {
            showRecords(label, records);
        });
        layout->addWidget(button);
    }

    QWidget *partnersCard(const Snapshot &data, const QHash<QString, int> &offersByCompany) {
        auto *card = glassCard();
        auto *layout = Theme::vbox(card, 20, 10);
        layout->addWidget(Theme::sectionHead("Top Recruiting Partners by Extended Offers",
                                             "Only companies with recorded offers are shown."));
        QVector<QPair<int, QString>> ranked;
        for (auto it = offersByCompany.cbegin(); it != offersByCompany.cend(); ++it)
            ranked.append({ it.value(), it.key() });
        std::sort(ranked.begin(), ranked.end(), [](const auto &left, const auto &right) {
            return left.first == right.first ? left.second < right.second : left.first > right.first;
        });
        for (int index = 0; index < qMin(5, ranked.size()); ++index) {
            const QString company = ranked[index].second;
            QStringList roles;
            double peak = 0.0;
            for (const Company &drive : data.drives) {
                if (drive.getName().compare(company, Qt::CaseInsensitive) != 0) continue;
                if (!roles.contains(drive.getJobRole())) roles.append(drive.getJobRole());
                peak = qMax(peak, drive.lpa());
            }
            auto *row = new QPushButton;
            row->setFlat(true);
            row->setCursor(Qt::PointingHandCursor);
            row->setObjectName("placementSubRow");
            auto *line = new QHBoxLayout(row);
            line->setContentsMargins(10, 8, 10, 8);
            line->setSpacing(10);
            line->addWidget(Theme::logo(Util::initialsOf(company), index % 2 == 0, 34));
            auto *copy = new QVBoxLayout;
            copy->setSpacing(1);
            copy->addWidget(Theme::label(company, "h3"));
            copy->addWidget(Theme::label(roles.join(", "), "muted", nullptr, true));
            line->addLayout(copy, 1);
            line->addWidget(Theme::label(QString("%1 offer%2").arg(ranked[index].first)
                .arg(ranked[index].first == 1 ? "" : "s"), "value"));
            line->addWidget(Theme::pill(peak > 12 ? "Super Dream" :
                (peak >= 8 ? Fmt::lpa(peak) : "Recorded"), peak > 12 ? "success" : "info"));
            connect(row, &QPushButton::clicked, this, [this, company, data]() {
                QStringList details;
                for (const Company &drive : data.drives) {
                    if (drive.getName().compare(company, Qt::CaseInsensitive) != 0) continue;
                    int count = 0;
                    for (const Application &application : data.applications)
                        if (application.company == company && application.role == drive.getJobRole() &&
                            isOffer(application)) ++count;
                    details << QString("%1 · %2 · %3 · %4 offer(s)")
                        .arg(drive.getJobRole(), Fmt::lpa(drive.lpa()), drive.getDriveDate())
                        .arg(count);
                }
                showRecords(company + " recruiting details", details);
            });
            layout->addWidget(row);
        }
        if (ranked.isEmpty()) layout->addWidget(Theme::label("No extended offers recorded for this view.", "muted"));
        return card;
    }

    QWidget *offerAnalyticsCard(const QVector<Application> &applications,
                                const QHash<QString, int> &activeOfferCount, int extended,
                                int accepted, int declined, int pending, int backouts) {
        auto *card = glassCard();
        auto *layout = Theme::vbox(card, 20, 12);
        layout->addWidget(Theme::sectionHead("Offer Acceptance Analytics",
                                             "Offer histories are retained; declined offers are not removed."));
        int multiple = 0;
        for (auto it = activeOfferCount.cbegin(); it != activeOfferCount.cend(); ++it)
            if (it.value() > 1) ++multiple;
        const int total = qMax(1, extended);
        layout->addWidget(Theme::metricRow("Offers Extended", QString::number(extended),
                                           QString("%1%").arg(qRound(100.0 * extended / total)),
                                           100, "forest"));
        layout->addWidget(Theme::metricRow("Offers Accepted", QString::number(accepted),
                                           QString("%1%").arg(qRound(100.0 * accepted / total)),
                                           qRound(100.0 * accepted / total), "forest"));
        layout->addWidget(Theme::metricRow("Offers Declined", QString::number(declined),
                                           QString("%1%").arg(qRound(100.0 * declined / total)),
                                           qRound(100.0 * declined / total), "amber"));
        layout->addWidget(Theme::metricRow("Pending Responses", QString::number(pending),
                                           QString("%1%").arg(qRound(100.0 * pending / total)),
                                           qRound(100.0 * pending / total), "info"));
        layout->addWidget(Theme::metricRow("Recorded Offer Backouts", QString::number(backouts),
                                           "No offer history is deleted", 0, "amber"));
        layout->addWidget(Theme::metricRow("Students with Multiple Active Offers",
                                           QString::number(multiple), "Pending responses",
                                           0, multiple ? "amber" : "forest"));
        Q_UNUSED(applications);
        return card;
    }

    QWidget *atRiskCard(const Snapshot &data, const QVector<Student> &eligible,
                        const QSet<QString> &placed, const QHash<QString, Student> &studentByName,
                        const QHash<QString, QString> &eligibilityReasons,
                        bool noOpenDrives) {
        auto *card = glassCard();
        auto *layout = Theme::vbox(card, 20, 10);
        layout->addWidget(Theme::sectionHead("Unplaced & At-Risk Students",
            "Eligibility reasons use the approved drive criteria and current student records."));
        QSet<QString> eligibleEmails;
        for (const Student &student : eligible) eligibleEmails.insert(student.getEmail());
        QSet<QString> applied, waitingResults;
        for (const Application &application : data.applications)
        {
            applied.insert(application.student);
            if (application.stage() >= 0 && !isOffer(application))
                waitingResults.insert(application.student);
        }
        int shown = 0;
        for (const Student &student : data.students) {
            if (placed.contains(student.getName())) continue;
            QString reason;
            if (eligibleEmails.contains(student.getEmail())) {
                if (!applied.contains(student.getName()))
                    reason = "Eligible; has not applied";
                else if (waitingResults.contains(student.getName()))
                    reason = "Awaiting recruitment results";
                else
                    reason = "Application outcome recorded; eligible for other drives";
            } else if (noOpenDrives) {
                reason = "No current approved open drive in this view";
            } else {
                const QString candidateReason = eligibilityReasons.value(student.getEmail());
                reason = candidateReason.isEmpty()
                    ? QStringLiteral("Does not meet current drive criteria") : candidateReason;
            }
            auto *row = new QPushButton;
            row->setFlat(true);
            row->setCursor(Qt::PointingHandCursor);
            row->setObjectName("placementSubRow");
            auto *line = new QHBoxLayout(row);
            line->setContentsMargins(9, 7, 9, 7);
            line->setSpacing(8);
            auto *copy = new QVBoxLayout;
            copy->setSpacing(1);
            copy->addWidget(Theme::label(student.getName(), "h3"));
            copy->addWidget(Theme::label(
                QString("%1 · CGPA %2 · %3")
                    .arg(normalizeBranchName(student.branch()), student.getCgpa(), reason),
                "muted", nullptr, true));
            line->addLayout(copy, 1);
            line->addWidget(Theme::pill("Unplaced", "amber"));
            const auto selectedIt = studentByName.constFind(student.getName());
            const Student selected = selectedIt == studentByName.cend() ? student : selectedIt.value();
            connect(row, &QPushButton::clicked, this, [this, selected, data]() {
                StudentInfoDialog dialog(selected, data.applications, this);
                dialog.exec();
            });
            layout->addWidget(row);
            if (++shown == 6) break;
        }
        if (!shown) layout->addWidget(Theme::label("No unplaced students match this view.", "muted"));
        auto *all = Theme::button("View Student Registry →", "link");
        connect(all, &QPushButton::clicked, this, [this]() {
            if (ctx.navigate) ctx.navigate("Students");
        });
        layout->addWidget(all, 0, Qt::AlignRight);
        return card;
    }

    QWidget *driveTimelineCard(const Snapshot &data) {
        auto *card = glassCard();
        auto *layout = Theme::vbox(card, 20, 10);
        auto *calendar = Theme::button("Open Drives →", "link");
        connect(calendar, &QPushButton::clicked, this, [this]() {
            if (ctx.navigate) ctx.navigate("Drives");
        });
        layout->addWidget(Theme::sectionHead("Drive Timeline & Monitoring",
            "Drive dates and pending candidate results are read from current records.", calendar));
        QVector<Company> drives = data.drives;
        std::stable_sort(drives.begin(), drives.end(), [](const Company &left, const Company &right) {
            return left.getDriveDate() < right.getDriveDate();
        });
        for (int index = 0; index < qMin(8, drives.size()); ++index) {
            const Company drive = drives[index];
            const QDate date = QDate::fromString(drive.getDriveDate(), Qt::ISODate);
            int total = 0, pending = 0, offers = 0;
            for (const Application &application : data.applications) {
                if (application.company != drive.getName() || application.role != drive.getJobRole()) continue;
                ++total;
                if (application.stage() >= 0 && !isOffer(application)) ++pending;
                if (isOffer(application)) ++offers;
            }
            QString status;
            QString tone;
            if (drive.getDriveStatus().compare("Completed", Qt::CaseInsensitive) == 0) {
                status = "Completed"; tone = "forest";
            } else if (!date.isValid() || date > QDate::currentDate()) {
                status = "Upcoming"; tone = "info";
            } else if (date == QDate::currentDate()) {
                status = "Ongoing"; tone = "success";
            } else if (pending > 0 && date.daysTo(QDate::currentDate()) > 14) {
                status = "Delayed"; tone = "amber";
            } else if (pending > 0) {
                status = "Results Pending"; tone = "amber";
            } else {
                status = "Completed"; tone = "forest";
            }
            const QString info = QString("%1 · %2 · %3 · %4 candidate%5 · %6 offer%7")
                .arg(drive.getName(), drive.getJobRole(),
                     date.isValid() ? date.toString("dd MMM yyyy") : QStringLiteral("Date not set"))
                .arg(total).arg(total == 1 ? "" : "s").arg(offers).arg(offers == 1 ? "" : "s");
            auto *row = new QPushButton;
            row->setFlat(true);
            row->setCursor(Qt::PointingHandCursor);
            row->setObjectName("placementSubRow");
            auto *line = new QHBoxLayout(row);
            line->setContentsMargins(10, 8, 10, 8);
            line->setSpacing(10);
            line->addWidget(Theme::label(info, "muted", nullptr, true), 1);
            line->addWidget(Theme::pill(status, tone));
            connect(row, &QPushButton::clicked, this, [this, drive, data]() {
                QStringList details{
                    QString("Role: %1").arg(drive.getJobRole()),
                    QString("CTC: %1").arg(Fmt::lpa(drive.lpa())),
                    QString("Drive date: %1").arg(drive.getDriveDate()),
                    QString("Status: %1").arg(drive.getDriveStatus()),
                    QString("Eligibility: %1").arg(drive.getEligibility().isEmpty()
                        ? "See configured CGPA, branch and backlog criteria" : drive.getEligibility())
                };
                for (const Application &application : data.applications)
                    if (application.company == drive.getName() && application.role == drive.getJobRole())
                        details << QString("%1 · %2").arg(application.student, application.status);
                showRecords(drive.getName() + " · " + drive.getJobRole(), details);
            });
            layout->addWidget(row);
        }
        if (drives.isEmpty())
            layout->addWidget(Theme::label("No drives match the selected academic year, branch and tier.", "muted"));
        return card;
    }

    QVector<QStringList> exportTable(const Snapshot &data) const {
        QVector<QStringList> table;
        table.append({ "Student", "Email", "Branch", "CGPA", "Placement Status",
                       "Company", "Role", "Application Status", "Offer Decision", "Offer CTC" });
        QHash<QString, Student> students;
        for (const Student &student : data.students) students.insert(student.getName(), student);
        for (const Application &application : data.applications) {
            const auto student = students.constFind(application.student);
            const QString email = student == students.cend() ? QString() : student->getEmail();
            const QString branch = student == students.cend()
                ? QStringLiteral("Unassigned") : normalizeBranchName(student->branch());
            const QString cgpa = student == students.cend() ? QString() : student->getCgpa();
            const QString status = student == students.cend() ? QString() : student->getStatus();
            table.append({ application.student, email, branch, cgpa, status,
                application.company, application.role, application.status, application.offerDecision,
                application.offerCtc });
        }
        return table;
    }

    QStringList exportRows(const Snapshot &data) const {
        QStringList rows;
        for (const QStringList &row : exportTable(data)) rows << Theme::csvLine(row);
        return rows;
    }

    QString summaryText(const Snapshot &data) const {
        int offers = 0;
        QSet<QString> placed;
        for (const Application &application : data.applications) {
            if (isOffer(application)) ++offers;
            if (isAccepted(application)) placed.insert(application.student);
        }
        return QString("PlaceBridge Placement Summary\nAcademic year: %1\nBranch: %2\nDrive tier: %3\n"
                       "Registered students: %4\nUnique placed students: %5\nOffers extended: %6\n"
                       "Applications: %7\nRecruitment drives: %8\n")
            .arg(seasonFilter->currentText(), branchFilter->currentText(), tierFilter->currentText())
            .arg(data.students.size()).arg(placed.size()).arg(offers)
            .arg(data.applications.size()).arg(data.drives.size());
    }

    QString reportHtml(const Snapshot &data) const {
        QString html = QStringLiteral("<h1>PlaceBridge Placement Summary</h1><p>%1</p>"
            "<table border='1' cellspacing='0' cellpadding='5'><thead><tr>")
            .arg(summaryText(data).toHtmlEscaped().replace('\n', QStringLiteral("<br>")));
        const QVector<QStringList> rows = exportTable(data);
        for (int row = 0; row < rows.size(); ++row) {
            const QString closeTag = row == 0 ? QStringLiteral("</th>") : QStringLiteral("</td>");
            for (const QString &value : rows[row])
                html += (row == 0 ? QStringLiteral("<th>") : QStringLiteral("<td>")) +
                        value.toHtmlEscaped() + closeTag;
            html += QStringLiteral("</tr>");
            if (row == 0) html += QStringLiteral("</thead><tbody>");
        }
        html += QStringLiteral("</tbody></table>");
        return html;
    }

    void exportCsv() {
        const Snapshot data = snapshot();
        Theme::saveTextFile(this, "Export filtered placement data", "placement_data.csv",
                            "CSV files (*.csv)", exportRows(data).join('\n') + '\n');
    }

    void exportXlsx() {
        const QString path = QFileDialog::getSaveFileName(this, "Export filtered data as XLSX",
            QDir::homePath() + "/placement_data.xlsx", "Excel workbook (*.xlsx)");
        if (path.isEmpty()) return;
        QString sheet = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData>";
        auto escape = [](QString value) {
            value.replace('&', "&amp;"); value.replace('<', "&lt;");
            value.replace('>', "&gt;"); value.replace('"', "&quot;");
            return value;
        };
        const QVector<QStringList> rows = exportTable(snapshot());
        for (int row = 0; row < rows.size(); ++row) {
            const QStringList &values = rows[row];
            sheet += QString("<row r=\"%1\">").arg(row + 1);
            for (int col = 0; col < values.size(); ++col) {
                QString column;
                int number = col + 1;
                while (number > 0) {
                    column.prepend(QChar('A' + (number - 1) % 26));
                    number = (number - 1) / 26;
                }
                sheet += QString("<c r=\"%1%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t>"
                                 "</is></c>").arg(column).arg(row + 1).arg(escape(values[col]));
            }
            sheet += "</row>";
        }
        sheet += "</sheetData></worksheet>";
        QZipWriter zip(path);
        zip.addFile("[Content_Types].xml", QByteArray(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
            "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
            "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
            "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
            "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
            "</Types>"));
        zip.addFile("_rels/.rels", QByteArray(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
            "</Relationships>"));
        zip.addFile("xl/workbook.xml", QByteArray(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
            "<sheets><sheet name=\"Placement Data\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>"));
        zip.addFile("xl/_rels/workbook.xml.rels", QByteArray(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
            "</Relationships>"));
        zip.addFile("xl/worksheets/sheet1.xml", sheet.toUtf8());
        zip.close();
        if (zip.status() != QZipWriter::NoError) {
            QMessageBox::critical(this, "Export failed", "The filtered workbook could not be written.");
            return;
        }
        Theme::toast(this, "Filtered XLSX exported");
    }

    void exportPdf() {
        const QString path = QFileDialog::getSaveFileName(this, "Export PDF report",
            QDir::homePath() + "/placement_report.pdf", "PDF files (*.pdf)");
        if (path.isEmpty()) return;
        QPdfWriter pdf(path);
        pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setPageMargins(QMarginsF(18, 18, 18, 18), QPageLayout::Millimeter);
        QTextDocument document;
        document.setHtml(reportHtml(snapshot()));
        document.print(&pdf);
        Theme::toast(this, "Filtered PDF report exported");
    }

    void printPreview() {
        QPrinter printer(QPrinter::HighResolution);
        QPrintPreviewDialog preview(&printer, this);
        connect(&preview, &QPrintPreviewDialog::paintRequested, this,
            [this](QPrinter *target) {
                QTextDocument document;
                document.setHtml(reportHtml(snapshot()));
                document.print(target);
            });
        preview.exec();
    }

    void exportSummary() {
        const Snapshot data = snapshot();
        Theme::saveTextFile(this, "Export placement summary", "placement_summary.txt",
                            "Text files (*.txt)", summaryText(data));
    }
};

#endif // DASHBOARD_PAGE_H
