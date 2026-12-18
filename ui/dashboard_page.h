#ifndef DASHBOARD_PAGE_H
#define DASHBOARD_PAGE_H

#include "theme.h"
#include "context.h"
#include "dialogs.h"
#include "placement_officer.h"
#include <QMap>
#include <QSet>
#include <QMenu>
#include <QPdfWriter>
#include <QTextDocument>

// Custom glowing vertical bar chart for "Placed Students by Branch".
class DashboardBranchChart : public QWidget {
    QVector<QPair<QString, int>> data;

public:
    explicit DashboardBranchChart(const QVector<QPair<QString, int>> &d, QWidget *parent = nullptr)
        : QWidget(parent), data(d) {
        setMinimumHeight(210);
        setAccessibleName("Placed students by branch");
    }

protected:
    void paintEvent(QPaintEvent *) override {
        if (data.isEmpty()) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        int maxV = 1;
        for (const auto &d : data) maxV = qMax(maxV, d.second);
        const QRect r = rect().adjusted(8, 28, -8, -32);
        const int n = data.size();
        const int gap = qMax(10, qMin(22, r.width() / qMax(1, n * 3)));
        const int bw = qMax(14, qMin(46, (r.width() - gap * (n - 1)) / qMax(1, n)));
        const int totalW = n * bw + (n - 1) * gap;
        const int startX = r.left() + qMax(0, (r.width() - totalW) / 2);

        p.setPen(QPen(QColor(255, 255, 255, 24), 1, Qt::DotLine));
        for (int step = 1; step <= 2; ++step) {
            const int y = r.bottom() - r.height() * step / 2;
            p.drawLine(r.left(), y, r.right(), y);
        }
        p.setPen(QPen(QColor(255, 255, 255, 36), 1));
        p.drawLine(r.left(), r.bottom(), r.right(), r.bottom());

        QFont f(Theme::sans());
        f.setPixelSize(11);
        for (int i = 0; i < n; ++i) {
            const int v = data[i].second;
            const int h = v > 0 ? qMax(8, int(double(v) / maxV * r.height())) : 2;
            const int x = startX + i * (bw + gap);
            const QRect b(x, r.bottom() - h, bw, h);
            const bool peak = (v == maxV && v > 0);

            if (v > 0) {
                QLinearGradient grad(b.topLeft(), b.bottomLeft());
                grad.setColorAt(0.0, peak ? QColor("#2DD4BF") : QColor("#10B981"));
                grad.setColorAt(1.0, QColor(16, 185, 129, 75));
                p.setPen(Qt::NoPen);
                p.setBrush(grad);
                p.drawRoundedRect(b, 6, 6);
            } else {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(255, 255, 255, 30));
                p.drawRoundedRect(b, 1, 1);
            }

            f.setBold(true);
            p.setFont(f);
            p.setPen(peak ? QColor("#F8FAFC") : QColor("#CBD5E1"));
            const QString topLabel = peak
                ? QString("%1: %2 ★").arg(data[i].first.left(6)).arg(v)
                : QString::number(v);
            p.drawText(QRect(x - 16, b.top() - 22, bw + 32, 18), Qt::AlignCenter, topLabel);

            f.setBold(false);
            p.setFont(f);
            p.setPen(QColor("#94A3B8"));
            p.drawText(QRect(x - 14, r.bottom() + 8, bw + 28, 20), Qt::AlignCenter,
                       data[i].first.left(9));
        }
    }
};

// Horizontal rounded flow bar for "Recruitment Pipeline Flow".
class PipelineFlowBar : public QWidget {
    int value;
    int total;
    QColor startCol;
    QColor endCol;

public:
    PipelineFlowBar(int v, int t, const QColor &c1, const QColor &c2, QWidget *parent = nullptr)
        : QWidget(parent), value(v), total(qMax(1, t)), startCol(c1), endCol(c2) {
        setFixedHeight(16);
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF track(0, 2, qMax(10.0, width() - 34.0), 12);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 18));
        p.drawRoundedRect(track, 6, 6);

        const qreal ratio = qBound(0.0, double(value) / total, 1.0);
        const qreal fillW = value > 0 ? qMax(14.0, track.width() * ratio) : 0.0;
        if (fillW > 0) {
            const QRectF fill(track.left(), track.top(), fillW, track.height());
            QLinearGradient grad(fill.topLeft(), fill.topRight());
            grad.setColorAt(0.0, startCol);
            grad.setColorAt(1.0, endCol);
            p.setBrush(grad);
            p.drawRoundedRect(fill, 6, 6);
        }

        p.setPen(QColor("#F8FAFC"));
        p.setFont(QFont(Theme::sans(), 10, QFont::Bold));
        p.drawText(QRectF(width() - 30.0, 0, 30.0, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(value));
    }
};

// Admin / Placement Office home: live numbers & visual analytics matching the SaaS dark glass design.
class DashboardPage : public Theme::Page {
    Ctx ctx;

public:
    explicit DashboardPage(const Ctx &c) : ctx(c) {
        setObjectName("placementPortalPage");
        if (body) body->setObjectName("placementPortalBody");
        build();
    }

private:
    static QFrame *glassCard(const char *objName = "placementGlassCard") {
        auto *f = new QFrame;
        f->setObjectName(QString::fromLatin1(objName));
        f->setAttribute(Qt::WA_StyledBackground, true);
        return f;
    }

    QWidget *statGlassCard(const QString &value, const QString &title, const QString &sub,
                           const QString &badgeText, const QString &badgeTone) {
        auto *c = glassCard("placementStatCard");
        auto *v = Theme::vbox(c, 18, 6);
        auto *top = new QHBoxLayout;
        top->addWidget(Theme::label(value, "statValue"), 1);
        top->addWidget(Theme::pill(badgeText, badgeTone), 0, Qt::AlignVCenter);
        v->addLayout(top);
        v->addWidget(Theme::label(title, "h3"));
        v->addWidget(Theme::label(sub, "muted", nullptr, true));
        return c;
    }

    QWidget *rateGlassCard(int placedPct, int placed, int totalStudents) {
        auto *c = glassCard("placementStatCard");
        auto *row = new QHBoxLayout(c);
        row->setContentsMargins(18, 16, 18, 16);
        row->setSpacing(12);
        auto *left = new QVBoxLayout;
        left->setSpacing(4);
        left->addWidget(Theme::label(QString("%1%").arg(placedPct), "statValue"));
        left->addWidget(Theme::label("Overall Placement Rate", "h3"));
        left->addWidget(Theme::label(QString("%1 of %2 students placed").arg(placed).arg(totalStudents),
                                     "muted", nullptr, true));
        row->addLayout(left, 1);
        row->addWidget(new Theme::RingChart(placedPct, {}, "accent", 74), 0, Qt::AlignVCenter);
        return c;
    }

    void build() {
        DataStore *st = ctx.store;
        const auto students = st->students();
        const auto drives = st->drives();
        const auto apps = st->applications();
        const auto events = st->events();

        int placed = 0, active = 0;
        for (const Student &s : students) if (s.isPlaced()) ++placed;
        QSet<QString> companies, branches;
        double sum = 0, peak = 0;
        QString peakCo;
        QVector<double> packages;
        for (const Company &d : drives) {
            companies.insert(d.getName());
            if (d.getDriveStatus() != "Completed") ++active;
            sum += d.lpa();
            packages << d.lpa();
            if (d.lpa() > peak) { peak = d.lpa(); peakCo = d.getName(); }
        }
        for (const Student &s : students) branches.insert(s.branch());
        const double avg = drives.isEmpty() ? 0.0 : sum / drives.size();
        const int placedPct = students.isEmpty() ? 0 : qRound(100.0 * placed / students.size());

        // ---- Header Row (Title left, Actions right matching screenshot)
        auto *headRow = new QHBoxLayout;
        headRow->setSpacing(12);
        auto *headText = new QVBoxLayout;
        headText->setSpacing(2);
        auto *titleLbl = new QLabel("Placement Analytics");
        titleLbl->setObjectName("headTitle");
        auto *subLbl = new QLabel("Recruitment trends, compensation, and official placement metrics.");
        subLbl->setObjectName("headSub");
        headText->addWidget(titleLbl);
        headText->addWidget(subLbl);
        headRow->addLayout(headText, 1);

        auto addDrive = [this]() {
            DriveDialog dlg(QString(), this);
            if (dlg.exec() == QDialog::Accepted) { ctx.store->addDrive(dlg.drive()); Theme::toast(this, "Drive scheduled"); }
        };
        auto *schedBtn = Theme::button("Schedule New Drive", "primary");
        auto *addBtn = Theme::button("+ Add Company", "soft");
        QObject::connect(schedBtn, &QPushButton::clicked, this, addDrive);
        QObject::connect(addBtn, &QPushButton::clicked, this, addDrive);

        auto *exportBtn = Theme::button("Export Reports ▾", "soft");
        auto *exportMenu = new QMenu(exportBtn);
        QAction *csvAct = exportMenu->addAction("Export CSV");
        QAction *pdfAct = exportMenu->addAction("Export PDF Report");
        exportMenu->addSeparator();
        QAction *openReportsAct = exportMenu->addAction("Open Institutional Reporting Suite →");
        QObject::connect(csvAct, &QAction::triggered, this, [this]() { exportQuickCsv(); });
        QObject::connect(pdfAct, &QAction::triggered, this, [this, placed]() { exportQuickPdf(placed); });
        QObject::connect(openReportsAct, &QAction::triggered, this, [this]() {
            if (ctx.navigate) ctx.navigate("Reports");
        });
        exportBtn->setMenu(exportMenu);

        headRow->addWidget(schedBtn);
        headRow->addWidget(addBtn);
        headRow->addWidget(exportBtn);
        lay->addLayout(headRow);

        // ---- Row 1: 4 Stat Cards
        auto *stats = new Theme::ResponsiveGrid(220, 14);
        stats->addWidget(statGlassCard(QString::number(students.size()), "Registered Candidates",
                                       QString("Across %1 engineering branches").arg(branches.size()),
                                       "↗ Trend", "success"));
        stats->addWidget(rateGlassCard(placedPct, placed, students.size()));
        stats->addWidget(statGlassCard(QString::number(companies.size()), "Partner Companies",
                                       QString("%1 active campus drives scheduled").arg(active),
                                       "↗ Trend", "success"));
        stats->addWidget(statGlassCard(QString::number(avg, 'f', 1) + " LPA", "Average CTC Package",
                                       peak > 0 ? QString("Peak: %1 (%2)").arg(Fmt::lpa(peak), peakCo) : QStringLiteral("No drives yet"),
                                       peak > 0 ? "Peak " + Fmt::lpa(peak) : QStringLiteral("CTC"), "info"));
        lay->addWidget(stats);

        // ---- Row 2: Placed Students by Branch + Recruitment Pipeline Flow
        auto *mid = new Theme::ResponsiveGrid(420, 16);
        mid->addWidget(branchChartCard(students));
        mid->addWidget(pipelineCard(apps));
        lay->addWidget(mid);

        // ---- Row 3: Compensation Brackets + Top Partners + Upcoming Drive Events
        auto *bottom = new Theme::ResponsiveGrid(280, 16);
        bottom->addWidget(bracketsCard(packages));
        bottom->addWidget(topPartnersCard(drives, apps));
        bottom->addWidget(upcomingCard(events));
        lay->addWidget(bottom);

        // ---- Row 4: Recent Candidate Submissions
        lay->addWidget(recentTable(students, apps));
        lay->addStretch();
    }

    QWidget *branchChartCard(const QVector<Student> &students) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 20, 10);
        v->addWidget(Theme::sectionHead("Placed Students by Branch", "Counted from the student records"));
        QMap<QString, int> byBranch;
        for (const Student &s : students) {
            const QString b = s.branch().isEmpty() ? QStringLiteral("Other") : s.branch();
            if (!byBranch.contains(b)) byBranch.insert(b, 0);
            if (s.isPlaced()) byBranch[b]++;
        }
        QVector<QPair<QString, int>> chartData;
        for (auto it = byBranch.cbegin(); it != byBranch.cend(); ++it)
            chartData.append({ it.key(), it.value() });
        if (chartData.isEmpty()) v->addWidget(Theme::label("No students registered yet.", "muted"));
        else v->addWidget(new DashboardBranchChart(chartData));
        return c;
    }

    QWidget *pipelineCard(const QVector<Application> &apps) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 20, 14);
        v->addWidget(Theme::sectionHead("Recruitment Pipeline Flow", QString()));
        const int total = apps.size();
        int sh = 0, iv = 0, of = 0;
        for (const Application &a : apps) {
            if (a.stage() >= 1) ++sh;
            if (a.stage() >= 2) ++iv;
            if (a.stage() >= 3) ++of;
        }
        auto addStage = [&](const QString &name, int count, const QColor &c1, const QColor &c2) {
            auto *box = new QVBoxLayout;
            box->setSpacing(5);
            box->addWidget(Theme::label(name, "muted"));
            box->addWidget(new PipelineFlowBar(count, total, c1, c2));
            v->addLayout(box);
        };
        addStage("Applied", total, QColor("#0E7C66"), QColor("#2DD4BF"));
        addStage("Test Shortlisted", sh, QColor("#D97706"), QColor("#FBBF24"));
        addStage("In Interviews", iv, QColor("#0284C7"), QColor("#38BDF8"));
        addStage("Offers Extended", of, QColor("#059669"), QColor("#34D399"));
        v->addStretch();
        return c;
    }

    QWidget *bracketsCard(const QVector<double> &packages) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 20, 12);
        v->addWidget(Theme::sectionHead("Compensation Package Brackets", QString()));
        int b[4] = { 0, 0, 0, 0 };
        for (double val : packages) ++b[val >= 12 ? 0 : (val >= 8 ? 1 : (val >= 5 ? 2 : 3))];
        const QStringList labels = {
            "Above 12.0 LPA (Super Dream)",
            "8.0 to 12.0 LPA (Dream Tier)",
            "5.0 to 8.0 LPA (Standard Tier)",
            "Below 5.0 LPA"
        };
        for (int i = 0; i < 4; ++i) {
            const int pct = packages.isEmpty() ? 0 : qRound(100.0 * b[i] / packages.size());
            v->addWidget(Theme::metricRow(labels[i], QString("%1 drive(s)").arg(b[i]),
                                          QString("%1%").arg(pct), pct, i < 2 ? "forest" : "amber"));
        }
        v->addStretch();
        return c;
    }

    QWidget *topPartnersCard(const QVector<Company> &drives, const QVector<Application> &apps) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 20, 12);
        v->addWidget(Theme::sectionHead("Top Recruiting Partners by Offers", QString()));
        QMap<QString, int> offersBy;
        for (const Application &a : apps) if (a.stage() >= 3) offersBy[a.company]++;
        QVector<QPair<int, QString>> top;
        for (auto it = offersBy.cbegin(); it != offersBy.cend(); ++it) top.append({ it.value(), it.key() });
        std::sort(top.begin(), top.end(), [](const auto &x, const auto &y) { return x.first > y.first; });

        int rank = 0;
        for (const auto &t : top) {
            if (rank++ == 3) break;
            QStringList roles;
            for (const Company &d : drives)
                if (d.getName() == t.second && !roles.contains(d.getJobRole())) roles << d.getJobRole();
            auto *rowCard = new QFrame;
            rowCard->setObjectName("placementSubRow");
            rowCard->setAttribute(Qt::WA_StyledBackground, true);
            auto *r = new QHBoxLayout(rowCard);
            r->setContentsMargins(10, 9, 10, 9);
            r->setSpacing(10);
            r->addWidget(Theme::logo(Util::initialsOf(t.second), rank % 2 == 1, 34));
            auto *nm = new QVBoxLayout;
            nm->setSpacing(1);
            nm->addWidget(Theme::label(t.second, "h3"));
            nm->addWidget(Theme::label(roles.join(", "), "muted", nullptr, true));
            r->addLayout(nm, 1);
            r->addWidget(Theme::label(QString("%1 offer%2").arg(t.first).arg(t.first == 1 ? "" : "s"), "value"));
            v->addWidget(rowCard);
        }
        if (top.isEmpty()) v->addWidget(Theme::label("No offers recorded yet.", "muted"));
        v->addStretch();
        return c;
    }

    QWidget *upcomingCard(const QVector<Event> &events) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 20, 10);
        auto *calLink = Theme::button("View Full Calendar →", "link");
        QObject::connect(calLink, &QPushButton::clicked, this, [this]() { if (ctx.navigate) ctx.navigate("Calendar"); });
        v->addWidget(Theme::sectionHead("Upcoming Drive Events", QString()));

        int shown = 0;
        for (const Event &e : events) {
            if (e.date < QDate::currentDate()) continue;
            const QString state = e.state.trimmed();
            if (state.compare("Completed", Qt::CaseInsensitive) == 0 ||
                state.compare("Cancelled", Qt::CaseInsensitive) == 0) continue;
            if (shown++ == 3) break;
            auto *rowCard = new QFrame;
            rowCard->setObjectName("placementSubRow");
            rowCard->setAttribute(Qt::WA_StyledBackground, true);
            auto *t = new QVBoxLayout(rowCard);
            t->setContentsMargins(12, 9, 12, 9);
            t->setSpacing(2);
            t->addWidget(Theme::label(e.date.toString("dd MMM") + (e.time.isEmpty() ? "" : ", " + e.time), "h3"));
            t->addWidget(Theme::label(e.title, "muted", nullptr, true));
            v->addWidget(rowCard);
        }
        if (shown == 0) v->addWidget(Theme::label("No upcoming events. Use Calendar to schedule one.", "muted", nullptr, true));
        v->addStretch();
        v->addWidget(calLink, 0, Qt::AlignRight);
        return c;
    }

    QWidget *recentTable(const QVector<Student> &students, const QVector<Application> &apps) {
        const int n = qMin(5, students.size());
        auto *t = Theme::table({ "CANDIDATE NAME", "BRANCH", "CGPA", "TARGET COMPANY", "SELECTION STATUS", "ACTIONS" });
        t->setRowCount(n);
        for (int i = 0; i < n; ++i) {
            const Student &s = students[students.size() - 1 - i];
            QString target = "—";
            for (const Application &a : apps) if (a.student == s.getName()) { target = a.company; break; }
            Theme::setText(t, i, 0, s.getName(), true);
            Theme::setText(t, i, 1, s.branch());
            Theme::setText(t, i, 2, s.getCgpa());
            Theme::setText(t, i, 3, target);
            t->setCellWidget(i, 4, Theme::cell(Theme::statusPill(s.getStatus())));
            auto *b = Theme::button("View Profile", "soft");
            QObject::connect(b, &QPushButton::clicked, this, [this, s, apps]() {
                StudentInfoDialog dlg(s, apps, this);
                dlg.exec();
            });
            t->setCellWidget(i, 5, Theme::cell(b));
        }
        Theme::fitTable(t);
        auto *all = Theme::button("Full Registry →", "link");
        QObject::connect(all, &QPushButton::clicked, this, [this]() { if (ctx.navigate) ctx.navigate("Students"); });
        auto *card = glassCard();
        auto *cv = new QVBoxLayout(card);
        cv->setContentsMargins(0, 0, 0, 4);
        cv->setSpacing(0);
        auto *hw = new QWidget;
        auto *hl = new QVBoxLayout(hw);
        hl->setContentsMargins(18, 16, 18, 10);
        hl->addWidget(Theme::sectionHead("Recent Candidate Submissions",
                                         "Most recently registered records from the data store.", all));
        cv->addWidget(hw);
        cv->addWidget(t);
        return card;
    }

    void exportQuickCsv() {
        QString out = Theme::csvLine({ "Name", "E-mail", "Branch", "CGPA", "Status", "Applications", "Offers" });
        const auto apps = ctx.store->applications();
        for (const Student &s : ctx.store->students()) {
            int n = 0, o = 0;
            for (const Application &a : apps) if (a.student == s.getName()) { ++n; if (a.stage() >= 3) ++o; }
            out += Theme::csvLine({ s.getName(), s.getEmail(), s.branch(), s.getCgpa(), s.getStatus(), QString::number(n), QString::number(o) });
        }
        Theme::saveTextFile(this, "Export placement data", "placement_data.csv", "CSV files (*.csv)", out);
    }

    void exportQuickPdf(int placed) {
        const QString path = QFileDialog::getSaveFileName(this, "Export PDF report", QDir::homePath() + "/placement_report.pdf", "PDF files (*.pdf)");
        if (path.isEmpty()) return;
        QPdfWriter pdf(path);
        pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setPageMargins(QMarginsF(18, 18, 18, 18), QPageLayout::Millimeter);
        QTextDocument doc;
        doc.setDefaultFont(QFont("Courier New", 10));
        QString text = QString("PlaceBridge · Campus Placement Office\nPlaced Students: %1 / %2\n\n")
                           .arg(placed).arg(ctx.store->students().size());
        for (const Student &s : ctx.store->students())
            text += QString("%1  |  %2  |  CGPA %3  |  %4\n").arg(s.getName(), -20).arg(s.branch(), -24).arg(s.getCgpa(), -4).arg(s.getStatus());
        doc.setPlainText(text);
        doc.print(&pdf);
        Theme::toast(this, "PDF report exported");
    }
};

#endif // DASHBOARD_PAGE_H
