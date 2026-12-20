#ifndef STUDENT_PORTAL_H
#define STUDENT_PORTAL_H

#include "theme.h"
#include "context.h"
#include "dialogs.h"
#include <QSettings>
#include <QPdfWriter>
#include <QTextDocument>
#include <QSaveFile>
#include <QDesktopServices>
#include <QUrl>
#include <QHash>
#include <QSet>
#include <QScrollArea>
#include <QScreen>
#include <QGuiApplication>
#include <algorithm>

// Student's own workspace: profile, checklist, applications, recommended drives & schedule.
// `compact` stacks everything in one column (used by the Mobile View window).
class StudentPortalPage : public Theme::Page {
    Ctx ctx;
    bool compact;
    QString email;
    QBoxLayout *responsiveContentLayout = nullptr;

public:
    StudentPortalPage(const Ctx &c, bool compactMode = false) : ctx(c), compact(compactMode) {
        setObjectName("studentPortalPage");
        if (body) body->setObjectName("studentPortalBody");
        if (auto *me = dynamic_cast<Student *>(ctx.user)) email = me->getEmail();
        if (compact) lay->setContentsMargins(14, 14, 14, 20);
        build();
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        Theme::Page::resizeEvent(event);
        if (responsiveContentLayout)
            responsiveContentLayout->setDirection(width() < 820
                ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    }

private:
    static QFrame *glassCard() {
        auto *f = new QFrame;
        f->setObjectName("studentGlassCard");
        f->setAttribute(Qt::WA_StyledBackground, true);
        return f;
    }

    static QFrame *subCard() {
        auto *f = new QFrame;
        f->setObjectName("studentSubCard");
        f->setAttribute(Qt::WA_StyledBackground, true);
        return f;
    }

    QWidget *kpiCard(const QString &value, const QString &title, const QString &sub,
                     const QString &badgeText, const QString &badgeTone) {
        auto *c = glassCard();
        c->setObjectName("studentStatCard");
        auto *v = Theme::vbox(c, 18, 6);
        auto *top = new QHBoxLayout;
        top->addWidget(Theme::label(value, "statValue"), 1);
        top->addWidget(Theme::pill(badgeText, badgeTone), 0, Qt::AlignVCenter);
        v->addLayout(top);
        v->addWidget(Theme::label(title, "h3"));
        v->addWidget(Theme::label(sub, "muted", nullptr, true));
        return c;
    }

    void build() {
        const auto found = ctx.store->findStudent(email);
        if (!found) {
            lay->addWidget(Theme::label("Your student profile could not be found. Please contact the placement office.", "muted", nullptr, true));
            return;
        }
        const Student s = *found;
        const auto allApps = ctx.store->applications();

        // Keep page heading clean: Upload Resume, Edit Profile, and Document Vault
        // live inside the Profile Actions panel instead of beside the page heading/topbar.
        QList<QPushButton *> heroActions;
        if (!compact) {
            auto *mobile = Theme::button("Mobile View", "soft");
            QObject::connect(mobile, &QPushButton::clicked, this, [this]() { openMobile(); });
            heroActions = { mobile };
        }
        lay->addWidget(Theme::hero("Candidate Career Portal",
                                   compact ? "My Profile" : "Student Career Workspace",
                                   "Track verified placement status, inline offer & interview actions, matched drives, and upcoming deadlines.",
                                   heroActions));

        if (!compact) {
            const auto eligibility = ctx.store->eligibilityForVisibleDrives(email);
            QSet<QString> appliedKeys;
            int myApps = 0, offers = 0;
            for (const Application &a : allApps) {
                if (a.student != s.getName()) continue;
                ++myApps;
                appliedKeys.insert(a.driveKey());
                if (a.stage() >= 3) ++offers;
            }
            int eligibleCount = 0;
            for (const Company &d : ctx.store->drives()) {
                if (d.getDriveStatus() != "Open" || !d.isApproved()) continue;
                const QString key = Application::driveKey(d.getName(), d.getJobRole());
                if (!appliedKeys.contains(key) && eligibility.value(key).isEmpty()) ++eligibleCount;
            }
            const bool hasResume = !resumePath().isEmpty() || !ctx.store->studentDocuments(email).isEmpty();
            int filled = (!s.getName().isEmpty()) + (!s.getCourse().isEmpty()) + (s.cgpaValue() >= 0) +
                         (!s.getRollNo().isEmpty()) + (!s.skillList().isEmpty()) +
                         (s.testValue() >= 0) + hasResume + (!s.getEmail().isEmpty());
            const int pct = qRound(100.0 * filled / 8);

            auto *stats = new Theme::ResponsiveGrid(210, 14);
            stats->addWidget(kpiCard(QString::number(eligibleCount), "Eligible Open Drives",
                                     "Matched to your CGPA & branch",
                                     eligibleCount > 0 ? QStringLiteral("Open Now") : QStringLiteral("Updated"), "success"));
            stats->addWidget(kpiCard(QString::number(myApps), "Active Applications",
                                     offers > 0 ? QString("%1 offer(s) extended").arg(offers) : QStringLiteral("Across campus drives"),
                                     offers > 0 ? QStringLiteral("Offer Ready") : QStringLiteral("In Pipeline"),
                                     offers > 0 ? "success" : "info"));
            const bool profileVerified = s.isVerified() || s.isPlaced();
            stats->addWidget(kpiCard(QString("%1%").arg(pct), "Profile Readiness",
                                     profileVerified ? QStringLiteral("Verified by placement office") : QStringLiteral("Verification pending"),
                                     profileVerified ? QStringLiteral("Verified") : QStringLiteral("Pending"),
                                     profileVerified ? "success" : "warning"));
            stats->addWidget(kpiCard(s.cgpaValue() >= 0 ? s.getCgpa() : QStringLiteral("—"), "Cumulative CGPA",
                                     s.testValue() >= 0 ? QString("Online test: %1 / 100").arg(s.testValue()) : QStringLiteral("Online test pending"),
                                     s.getStatus(), Theme::toneFor(s.getStatus())));
            lay->addWidget(stats);
        }

        auto *leftCol = new QWidget;
        auto *lv = new QVBoxLayout(leftCol);
        lv->setContentsMargins(0, 0, 0, 0);
        lv->setSpacing(18);
        lv->addWidget(profileCard(s));
        lv->addWidget(upcomingScheduleCard());

        auto *rightCol = new QWidget;
        auto *rv = new QVBoxLayout(rightCol);
        rv->setContentsMargins(0, 0, 0, 0);
        rv->setSpacing(18);
        rv->addWidget(applicationsCard(s, allApps));
        rv->addWidget(recommendedCard(s, allApps));

        if (compact) {
            lay->addWidget(leftCol);
            lay->addWidget(rightCol);
        } else {
            responsiveContentLayout = new QBoxLayout(QBoxLayout::LeftToRight);
            responsiveContentLayout->setSpacing(18);
            responsiveContentLayout->addWidget(leftCol, 2, Qt::AlignTop);
            responsiveContentLayout->addWidget(rightCol, 3, Qt::AlignTop);
            lay->addLayout(responsiveContentLayout);
            responsiveContentLayout->setDirection(width() < 820
                ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        }
        lay->addStretch();
    }

    QString resumePath() const { return QSettings().value("resume/" + email).toString(); }

    QWidget *profileCard(const Student &s) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 22, 13);
        v->addWidget(Theme::logo(s.initials(), true, 78), 0, Qt::AlignHCenter);
        auto *nm = Theme::label(s.getName(), "bigName");
        nm->setAlignment(Qt::AlignCenter);
        v->addWidget(nm);
        auto *meta = Theme::label(s.getCourse() + (s.getRollNo().isEmpty() ? "" : "  ·  Roll No " + s.getRollNo()), "muted", nullptr, true);
        meta->setAlignment(Qt::AlignCenter);
        v->addWidget(meta);
        const bool profileVerified = s.isVerified() || s.isPlaced();
        v->addWidget(Theme::pill(profileVerified ? "Profile Verified" : "Verification Pending",
                                 profileVerified ? "success" : "warning"), 0, Qt::AlignHCenter);
        v->addWidget(Theme::divider());

        auto fact = [&](const QString &k, QWidget *val) {
            auto *row = new QHBoxLayout;
            auto *key = Theme::label(k, "eyebrow", nullptr, true);
            key->setMinimumWidth(0);
            row->addWidget(key, 1);
            if (auto *value = qobject_cast<QLabel *>(val)) {
                value->setWordWrap(true);
                value->setMinimumWidth(0);
            }
            row->addWidget(val, 1, Qt::AlignRight);
            v->addLayout(row);
        };
        fact("CUMULATIVE CGPA", Theme::label(s.cgpaValue() >= 0 ? s.getCgpa() + " / 10.0" : "Not recorded", "value"));
        fact("ONLINE TEST SCORE", Theme::label(s.testValue() >= 0 ? QString::number(s.testValue()) + " / 100" : "Not taken", "value"));
        fact("PLACEMENT STATUS", Theme::statusPill(s.getStatus()));
        fact("CAMPUS E-MAIL", Theme::label(s.getEmail(), "muted"));

        const QString resume = resumePath();
        const QStringList skills = s.skillList();
        const bool hasBasics = !s.getName().isEmpty() && !s.getCourse().isEmpty() && !s.getRollNo().isEmpty() && s.cgpaValue() >= 0;
        const bool hasSkills = !skills.isEmpty();
        const bool hasResume = !resume.isEmpty() || !ctx.store->studentDocuments(email).isEmpty();
        const bool hasPortfolio = !s.getProjects().trimmed().isEmpty() || !s.getLinks().trimmed().isEmpty();
        const bool isVerified = s.isVerified() || s.isPlaced();

        int filled = 0;
        filled += !s.getName().isEmpty();
        filled += !s.getCourse().isEmpty();
        filled += s.cgpaValue() >= 0;
        filled += !s.getRollNo().isEmpty();
        filled += hasSkills;
        filled += s.testValue() >= 0;
        filled += hasResume;
        filled += !s.getEmail().isEmpty();
        const int pct = qRound(100.0 * filled / 8);

        v->addWidget(Theme::divider());
        v->addWidget(Theme::metricRow("Profile completeness",
                                      resume.isEmpty() ? "Upload a resume & complete profile steps"
                                                       : "Resume: " + QFileInfo(resume).fileName(),
                                      QString("%1%").arg(pct), pct, "forest"));

        // Profile-completeness checklist
        v->addWidget(Theme::label("COMPLETENESS CHECKLIST", "eyebrow"));
        auto addCheckItem = [&](const QString &labelText, bool done, const QString &actionLabel,
                                std::function<void()> onClick) {
            auto *item = new QFrame;
            item->setObjectName("studentChecklistItem");
            item->setProperty("done", done);
            item->setAttribute(Qt::WA_StyledBackground, true);
            auto *row = new QHBoxLayout(item);
            row->setContentsMargins(10, 7, 10, 7);
            row->setSpacing(8);
            auto *icon = new QLabel(done ? "✓" : "○");
            icon->setStyleSheet(done ? "color:#10B981; font-weight:800; font-size:12px;"
                                     : "color:#F59E0B; font-weight:800; font-size:12px;");
            auto *lbl = Theme::label(labelText, done ? "muted" : "value", nullptr, true);
            row->addWidget(icon);
            row->addWidget(lbl, 1);
            if (!done && !actionLabel.isEmpty() && onClick) {
                auto *btn = Theme::button(actionLabel, "link");
                btn->setStyleSheet("font-size:11px;");
                QObject::connect(btn, &QPushButton::clicked, this, onClick);
                row->addWidget(btn);
            } else if (done) {
                auto *ok = Theme::label("Done", "muted");
                ok->setStyleSheet("color:#5EEAD4; font-size:10px; font-weight:700;");
                row->addWidget(ok);
            }
            v->addWidget(item);
        };
        addCheckItem("Academic & Roll No details", hasBasics, "Edit", [this, s]() { editProfile(s); });
        addCheckItem("Technical skills listed", hasSkills, "Add", [this, s]() { editProfile(s); });
        addCheckItem("Resume uploaded", hasResume, "Upload", [this]() { uploadResume(); });
        addCheckItem("Projects & portfolio links", hasPortfolio, "Add", [this, s]() { editProfile(s); });
        addCheckItem("Placement office verification", isVerified, "", nullptr);

        if (!skills.isEmpty()) {
            v->addWidget(Theme::label("VERIFIED SKILLS", "eyebrow"));
            auto *sk = new QHBoxLayout;
            sk->setSpacing(6);
            for (const QString &x : skills.mid(0, compact ? 2 : 4)) sk->addWidget(Theme::label(x, "skill"));
            sk->addStretch();
            v->addLayout(sk);
        }

        if (!compact) {
            v->addWidget(Theme::divider());
            v->addWidget(Theme::label("PROFILE & DOCUMENT ACTIONS", "eyebrow"));
            auto *actionsGrid = new Theme::ResponsiveGrid(130, 8);
            auto *uploadBtn = Theme::button("Upload Resume", "primary");
            auto *editBtn = Theme::button("Edit Profile", "soft");
            auto *vaultBtn = Theme::button("Document Vault", "soft");
            auto *studioBtn = Theme::button("Resume Studio →", "ghost");
            QObject::connect(uploadBtn, &QPushButton::clicked, this, [this]() { uploadResume(); });
            QObject::connect(editBtn, &QPushButton::clicked, this, [this, s]() { editProfile(s); });
            QObject::connect(vaultBtn, &QPushButton::clicked, this, [this]() { documentVault(); });
            QObject::connect(studioBtn, &QPushButton::clicked, this, [this]() {
                if (ctx.navigate) ctx.navigate("Resume Studio");
            });
            actionsGrid->addWidget(uploadBtn);
            actionsGrid->addWidget(editBtn);
            actionsGrid->addWidget(vaultBtn);
            actionsGrid->addWidget(studioBtn);
            v->addWidget(actionsGrid);
        }
        return c;
    }

    QWidget *upcomingScheduleCard() {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 22, 12);
        auto *calLink = Theme::button("Full Calendar →", "link");
        QObject::connect(calLink, &QPushButton::clicked, this, [this]() {
            if (ctx.navigate) ctx.navigate("Calendar");
        });
        v->addWidget(Theme::sectionHead("Upcoming Deadlines & Schedule",
                                        "Interviews, assessments, and drive dates.", calLink));

        struct ScheduleItem {
            QDate date;
            QString title;
            QString subtitle;
            QString kind;
        };
        QVector<ScheduleItem> items;
        const QDate today = QDate::currentDate();
        for (const Event &ev : ctx.store->events()) {
            if (ev.date < today) continue;
            items.append({ ev.date,
                           ev.title.isEmpty() ? ev.company : ev.title,
                           (ev.company.isEmpty() ? "" : ev.company + "  ·  ") + (ev.time.isEmpty() ? "Scheduled" : ev.time),
                           ev.type.isEmpty() ? "Event" : ev.type });
        }
        for (const Company &d : ctx.store->drives()) {
            if (d.getDriveStatus() != "Open" || !d.isApproved()) continue;
            const QDate dt = d.date();
            if (!dt.isValid() || dt < today) continue;
            items.append({ dt, d.getName() + " — " + d.getJobRole(),
                           "Application / Drive cutoff  ·  " + Fmt::lpa(d.lpa()),
                           "Deadline" });
        }
        std::sort(items.begin(), items.end(), [](const ScheduleItem &a, const ScheduleItem &b) {
            return a.date < b.date;
        });

        const int limit = qMin(4, items.size());
        for (int i = 0; i < limit; ++i) {
            const ScheduleItem &item = items[i];
            auto *rowCard = subCard();
            auto *row = new QHBoxLayout(rowCard);
            row->setContentsMargins(12, 10, 12, 10);
            row->setSpacing(10);

            auto *dateBadge = new QLabel(item.date.toString("dd\nMMM").toUpper());
            dateBadge->setAlignment(Qt::AlignCenter);
            dateBadge->setFixedSize(44, 42);
            dateBadge->setStyleSheet(
                "background:rgba(16,185,129,28); color:#5EEAD4; border:1px solid rgba(45,212,191,78);"
                "border-radius:9px; font-size:10px; font-weight:800;");
            row->addWidget(dateBadge);

            auto *info = new QVBoxLayout;
            info->setSpacing(2);
            info->addWidget(Theme::label(item.title, "h3", nullptr, true));
            info->addWidget(Theme::label(item.subtitle, "muted", nullptr, true));
            row->addLayout(info, 1);

            row->addWidget(Theme::pill(item.kind, item.kind.compare("Interview", Qt::CaseInsensitive) == 0 ? "info" : "warning"),
                           0, Qt::AlignVCenter);
            v->addWidget(rowCard);
        }
        if (limit == 0) {
            v->addWidget(Theme::label("No upcoming deadlines or interviews scheduled yet.", "muted", nullptr, true));
        }
        return c;
    }

    QWidget *applicationsCard(const Student &s, const QVector<Application> &all) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 22, 12);
        v->addWidget(Theme::sectionHead("Active Applications",
                                        "Live round progress with inline offer & interview actions."));
        QHash<QString, QString> packageByDrive;
        for (const Company &d : ctx.store->drives())
            packageByDrive.insert(Application::driveKey(d.getName(), d.getJobRole()), d.getPackageOffer());
        const auto allEvents = ctx.store->events();
        int n = 0;
        for (const Application &a : all) {
            if (a.student != s.getName()) continue;
            ++n;
            const QString pkg = packageByDrive.value(a.driveKey());
            const QString note = a.stage() >= 3 ? "Offer issued. Accept or decline directly below."
                               : a.stage() == 2 ? "Interview rounds in progress."
                               : a.stage() == 1 ? "Shortlisted. Await your interview schedule."
                                                : "Application is being processed.";

            auto *itemCard = subCard();
            auto *itemLayout = new QVBoxLayout(itemCard);
            itemLayout->setContentsMargins(14, 12, 14, 12);
            itemLayout->setSpacing(10);

            auto *row = new QHBoxLayout;
            row->setSpacing(12);
            row->addWidget(Theme::logo(Util::initialsOf(a.company), n % 2 == 0), 0, Qt::AlignTop);
            auto *t = new QVBoxLayout;
            t->setSpacing(2);
            t->addWidget(Theme::label(a.company, "h3"));
            t->addWidget(Theme::label(a.role + (pkg.isEmpty() ? "" : "  ·  " + pkg), "muted", nullptr, true));
            t->addWidget(Theme::label(note, "muted", nullptr, true));
            row->addLayout(t, 1);
            row->addWidget(Theme::statusPill(a.status), 0, Qt::AlignTop);

            if (a.offerDecision == "Accepted") {
                row->addWidget(Theme::pill("Offer Accepted", "success"), 0, Qt::AlignTop);
            } else if (a.offerDecision == "Declined") {
                row->addWidget(Theme::pill("Offer Declined", "neutral"), 0, Qt::AlignTop);
            }
            if (a.stage() >= 0 && a.stage() < 3) {
                auto *withdraw = Theme::button("Withdraw", "danger");
                QObject::connect(withdraw, &QPushButton::clicked, this, [this, s, a]() {
                    if (QMessageBox::question(this, "Withdraw application",
                            QString("Withdraw your application to %1?").arg(a.company)) == QMessageBox::Yes &&
                        ctx.store->withdrawApplication(s.getName(), a.company, a.role))
                        Theme::toast(this, "Application withdrawn");
                });
                row->addWidget(withdraw, 0, Qt::AlignTop);
            }
            itemLayout->addLayout(row);

            // Inline Offer CTA Banner
            if (a.stage() == 3 && a.offerDecision.isEmpty()) {
                auto *banner = new QFrame;
                banner->setObjectName("studentOfferBanner");
                banner->setAttribute(Qt::WA_StyledBackground, true);
                auto *bh = new QHBoxLayout(banner);
                bh->setContentsMargins(12, 9, 12, 9);
                bh->setSpacing(8);
                auto *msg = Theme::label("🎉 Offer extended — respond & download offer letter", "value", nullptr, true);
                auto *accept = Theme::button("Accept Offer", "primary");
                auto *decline = Theme::button("Decline", "danger");
                QObject::connect(accept, &QPushButton::clicked, this, [this, a]() {
                    if (QMessageBox::question(this, "Accept offer",
                        QString("Accept the offer from %1? Other open applications will close.").arg(a.company))
                        == QMessageBox::Yes && ctx.store->acceptOffer(email, a.company, a.role)) {
                        generateOfferLetter(a);
                        Theme::toast(this, "Offer accepted");
                    }
                });
                QObject::connect(decline, &QPushButton::clicked, this, [this, a]() {
                    if (ctx.store->declineOffer(email, a.company, a.role))
                        Theme::toast(this, "Offer declined");
                });
                bh->addWidget(msg, 1);
                bh->addWidget(accept);
                bh->addWidget(decline);
                itemLayout->addWidget(banner);
            }

            // Inline Interview Slot / Feedback CTA Banner
            if (a.stage() == 2) {
                QPushButton *bookBtn = nullptr;
                QString slotText = "Interview stage active";
                for (const Event &event : allEvents) {
                    if (event.company != a.company || event.type.compare("Interview", Qt::CaseInsensitive) != 0 ||
                        event.date < QDate::currentDate()) continue;
                    slotText = QString("Interview slot available: %1 · %2").arg(event.date.toString("dd MMM"), event.time);
                    bookBtn = Theme::button("Book " + event.date.toString("dd MMM") + " Slot", "primary");
                    QObject::connect(bookBtn, &QPushButton::clicked, this, [this, a, event]() {
                        if (!ctx.store->bookInterviewSlot(email, a.company, a.role, event.title))
                            QMessageBox::information(this, "Slot unavailable",
                                "This slot could not be booked; it may already be occupied.");
                        else Theme::toast(this, "Interview slot booked");
                    });
                    break;
                }
                auto *banner = new QFrame;
                banner->setObjectName("studentInterviewBanner");
                banner->setAttribute(Qt::WA_StyledBackground, true);
                auto *bh = new QHBoxLayout(banner);
                bh->setContentsMargins(12, 9, 12, 9);
                bh->setSpacing(8);
                bh->addWidget(Theme::label(slotText, "value", nullptr, true), 1);
                if (bookBtn) bh->addWidget(bookBtn);
                auto *feedback = Theme::button("Drive Feedback", "soft");
                QObject::connect(feedback, &QPushButton::clicked, this, [this, a]() {
                    bool ok = false;
                    const int rating = QInputDialog::getInt(this, "Drive feedback", "Rating (1–5):",
                                                             5, 1, 5, 1, &ok);
                    if (!ok) return;
                    const QString comments = QInputDialog::getMultiLineText(
                        this, "Drive feedback", "Comments:");
                    if (!ctx.store->submitDriveFeedback(email, a.company, a.role, rating, comments))
                        QMessageBox::warning(this, "Feedback not saved", "Feedback could not be saved.");
                    else Theme::toast(this, "Thank you for your feedback");
                });
                bh->addWidget(feedback);
                itemLayout->addWidget(banner);
            }

            v->addWidget(itemCard);
        }
        if (n == 0) v->addWidget(Theme::label("No applications yet. Apply to an open drive below.", "muted", nullptr, true));
        return c;
    }

    QWidget *recommendedCard(const Student &s, const QVector<Application> &all) {
        auto *c = glassCard();
        auto *v = Theme::vbox(c, 22, 12);
        auto *more = Theme::button("All Drives →", "link");
        QObject::connect(more, &QPushButton::clicked, this, [this]() { if (ctx.navigate) ctx.navigate("Drives"); });
        v->addWidget(Theme::sectionHead("Recommended Drives",
                                        "Matched to your CGPA, branch, and skills — apply in one click.", more));
        const QHash<QString, QString> eligibility = ctx.store->eligibilityForVisibleDrives(email);
        QSet<QString> appliedKeys;
        for (const Application &a : all)
            if (a.student == s.getName()) appliedKeys.insert(a.driveKey());
        static const QRegularExpression separators("[^a-z0-9]+");

        struct MatchDrive {
            Company drive;
            bool skillMatched = false;
            bool cgpaMatched = false;
            bool branchMatched = false;
        };
        QVector<MatchDrive> matched;
        for (const Company &d : ctx.store->drives()) {
            if (d.getDriveStatus() != "Open" || !d.isApproved()) continue;
            const QString key = Application::driveKey(d.getName(), d.getJobRole());
            if (appliedKeys.contains(key) || !eligibility.value(key).isEmpty()) continue;

            const QStringList tokens = (d.getJobRole() + " " + d.getName() + " " + d.getJobDescription())
                                           .toCaseFolded().split(separators, Qt::SkipEmptyParts);
            bool skillMatch = false;
            for (const QString &skill : s.skillList())
                for (const QString &token : tokens)
                    if (skill.compare(token, Qt::CaseInsensitive) == 0) skillMatch = true;

            const bool cgpaMatch = d.minCgpaValue() <= 0 || s.cgpaValue() >= d.minCgpaValue();
            const bool branchMatch = d.allowsBranch(s.branch());
            matched.append({ d, skillMatch, cgpaMatch, branchMatch });
        }

        std::sort(matched.begin(), matched.end(), [](const MatchDrive &a, const MatchDrive &b) {
            if (a.skillMatched != b.skillMatched) return a.skillMatched > b.skillMatched;
            return a.drive.lpa() > b.drive.lpa();
        });

        const int limit = qMin(4, matched.size());
        for (int i = 0; i < limit; ++i) {
            const MatchDrive &m = matched[i];
            const Company &d = m.drive;

            auto *driveCard = subCard();
            auto *dh = new QHBoxLayout(driveCard);
            dh->setContentsMargins(14, 12, 14, 12);
            dh->setSpacing(12);
            dh->addWidget(Theme::logo(d.initials(), d.lpa() >= 20), 0, Qt::AlignTop);

            auto *t = new QVBoxLayout;
            t->setSpacing(5);
            t->addWidget(Theme::label(d.getName() + "  —  " + d.getJobRole(), "h3", nullptr, true));

            auto *tags = new QHBoxLayout;
            tags->setSpacing(6);
            tags->addWidget(Theme::pill(Fmt::lpa(d.lpa()), "success"));
            if (m.cgpaMatched)
                tags->addWidget(Theme::pill(d.minCgpaValue() > 0
                    ? QString("CGPA ≥ %1").arg(d.getMinCgpa()) : QStringLiteral("CGPA Match"), "info"));
            if (m.branchMatched)
                tags->addWidget(Theme::pill(d.getAllowedBranches().trimmed().isEmpty()
                    ? QStringLiteral("All Branches") : s.branch(), "neutral"));
            if (m.skillMatched) tags->addWidget(Theme::pill("Skill Match", "warning"));
            tags->addStretch();
            t->addLayout(tags);
            dh->addLayout(t, 1);

            auto *apply = Theme::button("Quick Apply", "primary");
            const Student me = s;
            QObject::connect(apply, &QPushButton::clicked, this, [this, me, d]() {
                const QString reason = ctx.store->eligibilityForDrive(email, d.getName(), d.getJobRole());
                if (!reason.isEmpty()) {
                    QMessageBox::information(this, "Not eligible", reason);
                    return;
                }
                if (ctx.store->addApplication({ me.getName(), d.getName(), d.getJobRole(), "Applied" }))
                    Theme::toast(this, QString("Application submitted to %1").arg(d.getName()));
                else QMessageBox::warning(this, "Application not submitted",
                                           "Your application could not be saved or you are not eligible.");
            });
            dh->addWidget(apply, 0, Qt::AlignVCenter);
            v->addWidget(driveCard);
        }
        if (limit == 0) v->addWidget(Theme::label("No new eligible drives match your profile right now.", "muted", nullptr, true));
        return c;
    }

    void uploadResume() {
        const QString path = QFileDialog::getOpenFileName(this, "Select your resume", QDir::homePath(),
                                                          "Documents (*.pdf *.doc *.docx)");
        if (path.isEmpty()) return;
        QFile source(path);
        if (!source.open(QIODevice::ReadOnly)) {
            QMessageBox::critical(this, "Upload failed", source.errorString());
            return;
        }
        const QByteArray contents = source.readAll();
        if (!ctx.store->addStudentDocument(email, QFileInfo(path).fileName(), contents)) {
            QMessageBox::warning(this, "Upload failed", "Document could not be saved (maximum 25 MB).");
            return;
        }
        QSettings().setValue("resume/" + email, path);
        emit ctx.store->changed();   // refresh the completeness bar
        Theme::toast(this, "Resume uploaded successfully");
    }

    void editProfile(Student student) {
        QDialog dialog(this);
        dialog.setWindowTitle("Edit student profile");
        auto *form = new QFormLayout(&dialog);
        auto *skills = new QLineEdit(student.getSkills());
        auto *projects = new QTextEdit(student.getProjects());
        auto *achievements = new QTextEdit(student.getAchievements());
        auto *links = new QLineEdit(student.getLinks());
        auto *backlogs = new QSpinBox;
        backlogs->setRange(0, 99);
        backlogs->setValue(student.getBacklogs());
        auto *batch = new QSpinBox;
        batch->setRange(0, QDate::currentDate().year() + 6);
        batch->setSpecialValueText("Not specified");
        batch->setValue(student.getBatchYear());
        form->addRow("Skills (comma separated)", skills);
        form->addRow("Projects", projects);
        form->addRow("Achievements", achievements);
        form->addRow("Links", links);
        form->addRow("Active backlogs", backlogs);
        form->addRow("Graduation year", batch);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return;
        student.setSkills(skills->text());
        student.setProjects(projects->toPlainText());
        student.setAchievements(achievements->toPlainText());
        student.setLinks(links->text());
        student.setBacklogs(backlogs->value());
        student.setBatchYear(batch->value());
        if (!ctx.store->updateStudentProfile(student))
            QMessageBox::warning(this, "Profile not saved", "The profile could not be saved.");
        else Theme::toast(this, "Profile saved");
    }

    void documentVault() {
        QDialog dialog(this);
        dialog.setWindowTitle("Document vault");
        dialog.resize(520, 400);
        auto *layout = new QVBoxLayout(&dialog);
        auto *list = new QListWidget;
        const auto documents = ctx.store->studentDocuments(email);
        for (const VaultDocument &document : documents) {
            auto *item = new QListWidgetItem(
                document.name + (document.verified ? "  ·  Verified" : "  ·  Pending verification"));
            item->setData(Qt::UserRole, document.id);
            list->addItem(item);
        }
        auto *empty = Theme::emptyState("No documents uploaded yet",
                                        "Upload a resume or another document to keep it here.");
        empty->setVisible(documents.isEmpty());
        list->setVisible(!documents.isEmpty());
        auto *upload = Theme::button("Upload document", "primary");
        auto *preview = Theme::button("Preview selected", "soft");
        auto *close = Theme::button("Close", "ghost");
        auto *buttons = new QHBoxLayout;
        buttons->addWidget(upload);
        buttons->addWidget(preview);
        buttons->addStretch();
        buttons->addWidget(close);
        layout->addWidget(empty, 1);
        layout->addWidget(list, 1);
        layout->addLayout(buttons);
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        bool uploaded = false;
        connect(upload, &QPushButton::clicked, &dialog, [this, &dialog, &uploaded]() {
            const QString path = QFileDialog::getOpenFileName(this, "Add document", QDir::homePath());
            if (path.isEmpty()) return;
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) {
                QMessageBox::critical(this, "Upload failed", file.errorString());
                return;
            }
            if (!ctx.store->addStudentDocument(email, QFileInfo(path).fileName(), file.readAll()))
                QMessageBox::warning(this, "Upload failed", "The document is empty or larger than 25 MB.");
            else {
                uploaded = true;
                dialog.accept();
            }
        });
        connect(preview, &QPushButton::clicked, &dialog, [this, list, documents]() {
            const auto *selected = list->currentItem();
            if (!selected) {
                QMessageBox::information(this, "Select a document", "Choose a document from the vault first.");
                return;
            }
            const qint64 id = selected->data(Qt::UserRole).toLongLong();
            for (const VaultDocument &document : documents) {
                if (document.id != id) continue;
                const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation)
                    + "/PlaceBridgeVault";
                if (!QDir().mkpath(dir)) {
                    QMessageBox::critical(this, "Preview failed", "Could not create a temporary folder.");
                    return;
                }
                const QString path = dir + "/" + QFileInfo(document.name).fileName();
                QSaveFile file(path);
                if (!file.open(QIODevice::WriteOnly) || file.write(document.content) != document.content.size() ||
                    !file.commit()) {
                    QMessageBox::critical(this, "Preview failed", "Could not stage this document.");
                    return;
                }
                if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
                    QMessageBox::warning(this, "Preview failed",
                                         "No application can open this document. Check that an app is "
                                         "associated with this file type.");
                return;
            }
        });
        dialog.exec();
        if (uploaded) Theme::toast(this, "Document added to your vault");
    }

    void generateOfferLetter(const Application &application) {
        const QString path = QFileDialog::getSaveFileName(this, "Save offer letter",
            QDir::homePath() + "/offer-letter.pdf", "PDF files (*.pdf)");
        if (path.isEmpty()) return;
        QPdfWriter pdf(path);
        pdf.setTitle("PlaceBridge offer letter");
        QTextDocument doc;
        doc.setHtml(QString("<h1>Placement Offer Acceptance</h1><p>Student: %1</p>"
                            "<p>Company: %2</p><p>Role: %3</p><p>Status: Accepted</p>")
                        .arg(application.student.toHtmlEscaped(), application.company.toHtmlEscaped(),
                             application.role.toHtmlEscaped()));
        doc.print(&pdf);
    }


    // Shows the portal at phone width so a student can check how their profile
    // reads on a small screen. No hard-coded background here: the dialog inherits
    // the active theme, which the old inline style sheet overrode in dark mode.
    void openMobile() {
        QDialog dialog(this);
        dialog.setWindowTitle("Mobile preview");

        const QRect available = QGuiApplication::primaryScreen()->availableGeometry();
        dialog.resize(qMin(420, available.width() - 32), qMin(780, available.height() - 64));
        dialog.setMinimumSize(280, 350);

        auto *layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(0, 0, 0, 0);

        auto *compactPortal = new StudentPortalPage(ctx, true);
        compactPortal->setObjectName("mobilePortalPage");
        layout->addWidget(compactPortal);   // Theme::Page already scrolls
        dialog.exec();
    }
};

#endif // STUDENT_PORTAL_H
