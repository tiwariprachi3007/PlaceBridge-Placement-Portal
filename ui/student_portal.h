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
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QButtonGroup>
#include <QCryptographicHash>
#include <QTimer>
#include <QGroupBox>
#include <QProgressBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QToolButton>
#include <QDateTime>
#include <QSignalBlocker>
#include <QMouseEvent>
#include <QHash>
#include <QSet>
#include <QScrollArea>
#include <QScreen>
#include <QGuiApplication>
#include <algorithm>

class StudentClickableFrame : public QFrame {
    std::function<void()> activated;

protected:
    void mouseReleaseEvent(QMouseEvent *event) override {
        QFrame::mouseReleaseEvent(event);
        if (event->button() == Qt::LeftButton && rect().contains(event->pos()) && activated)
            activated();
    }

public:
    explicit StudentClickableFrame(std::function<void()> onActivated, QWidget *parent = nullptr)
        : QFrame(parent), activated(std::move(onActivated)) {
        setCursor(Qt::PointingHandCursor);
        setToolTip("View application details");
    }
};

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

    struct ProfileChecks {
        bool hasBasics = false;
        bool hasSkills = false;
        bool hasResume = false;
        bool hasPortfolio = false;
        bool isVerified = false;
        int completenessPct = 0;
    };

    ProfileChecks evaluateProfile(const Student &s, const QString &resume) const {
        ProfileChecks p;
        p.hasBasics = !s.getName().isEmpty() && !s.getCourse().isEmpty() &&
                      !s.getRollNo().isEmpty() && s.cgpaValue() >= 0;
        p.hasSkills = !s.skillList().isEmpty();
        p.hasResume = QFileInfo::exists(resume);
        for (const VaultDocument &document : ctx.store->studentDocuments(email))
            p.hasResume |= document.category == "Resume";
        p.hasPortfolio = !s.getProjects().trimmed().isEmpty() || !s.getLinks().trimmed().isEmpty();
        p.isVerified = s.isVerified();
        const int filled = (!s.getName().isEmpty()) + (!s.getCourse().isEmpty()) +
                           (s.cgpaValue() >= 0) + (!s.getRollNo().isEmpty()) +
                           p.hasSkills + (s.testValue() >= 0) + p.hasResume +
                           (!s.getEmail().isEmpty());
        p.completenessPct = qRound(100.0 * filled / 8);
        return p;
    }

    QWidget *kpiCard(const QString &value, const QString &title, const QString &sub,
                     const QString &badgeText, const QString &badgeTone) {
        auto *c = glassCard();
        c->setObjectName("studentStatCard");
        c->setMinimumHeight(108);
        auto *v = Theme::vbox(c, 18, 6);
        auto *top = new QHBoxLayout;
        top->setSpacing(8);
        top->addWidget(Theme::label(value, "statValue"), 1);
        top->addWidget(Theme::pill(badgeText, badgeTone), 0, Qt::AlignVCenter);
        v->addLayout(top);
        v->addWidget(Theme::label(title, "h3"));
        v->addWidget(Theme::label(sub, "muted", nullptr, true));
        v->addStretch(1);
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
            QSet<QString> appliedCompanies;
            int myApps = 0, offers = 0;
            for (const Application &a : allApps) {
                if (a.student != s.getName()) continue;
                ++myApps;
                appliedCompanies.insert(a.company);
                if (a.stage() >= 3) ++offers;
            }

            const QDate today = QDate::currentDate();
            int deadlineCount = 0;
            QDate nearestDeadline;
            QString nearestDeadlineCompany;
            for (const Company &d : ctx.store->drives()) {
                if (d.getDriveStatus() != "Open" || !d.isApproved()) continue;
                const QDate dt = d.date();
                if (!dt.isValid() || dt < today) continue;
                ++deadlineCount;
                if (!nearestDeadline.isValid() || dt < nearestDeadline) {
                    nearestDeadline = dt;
                    nearestDeadlineCompany = d.getName();
                }
            }

            std::optional<Event> nextInterview;
            for (const Event &ev : ctx.store->events()) {
                if (ev.date < today || ev.type.compare("Interview", Qt::CaseInsensitive) != 0) continue;
                const bool forMe = ev.title.contains(s.getName(), Qt::CaseInsensitive) ||
                                   appliedCompanies.contains(ev.company);
                if (!forMe && nextInterview.has_value()) continue;
                if (!nextInterview.has_value() || ev.date < nextInterview->date ||
                    (forMe && !nextInterview->title.contains(s.getName(), Qt::CaseInsensitive))) {
                    nextInterview = ev;
                }
            }

            const int unreadCount = ctx.store->unreadNotificationCount(email);
            const auto notifs = ctx.store->notifications(email);
            const QString latestNotif = notifs.isEmpty()
                ? QStringLiteral("No recent placement alerts")
                : notifs.first().title;

            auto *stats = new Theme::ResponsiveGrid(220, 14);
            stats->addWidget(kpiCard(
                QString::number(myApps),
                "Active Applications",
                offers > 0 ? QString("%1 offer(s) extended").arg(offers) : QStringLiteral("Across campus drives"),
                offers > 0 ? QStringLiteral("Offer Ready") : QStringLiteral("In Pipeline"),
                offers > 0 ? "success" : "info"));
            stats->addWidget(kpiCard(
                QString::number(deadlineCount),
                "Upcoming Deadlines",
                nearestDeadline.isValid()
                    ? QString("Next: %1 · %2").arg(nearestDeadlineCompany, nearestDeadline.toString("dd MMM"))
                    : QStringLiteral("No immediate drive cutoffs"),
                deadlineCount > 0 ? QStringLiteral("Active") : QStringLiteral("Clear"),
                deadlineCount > 0 ? "warning" : "neutral"));
            stats->addWidget(kpiCard(
                nextInterview ? nextInterview->date.toString("dd MMM") : QStringLiteral("None"),
                "Next Interview",
                nextInterview
                    ? QString("%1 · %2").arg(nextInterview->time.isEmpty() ? QStringLiteral("TBD") : nextInterview->time,
                                             nextInterview->company.isEmpty() ? nextInterview->title : nextInterview->company)
                    : QStringLiteral("No interviews scheduled"),
                nextInterview ? nextInterview->state : QStringLiteral("Pending"),
                nextInterview ? Theme::toneFor(nextInterview->state) : "neutral"));
            stats->addWidget(kpiCard(
                QString::number(unreadCount),
                "Placement Notifications",
                latestNotif,
                unreadCount > 0 ? QStringLiteral("Unread") : QStringLiteral("Caught Up"),
                unreadCount > 0 ? "warning" : "success"));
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
        const QString resume = resumePath();
        const QStringList skills = s.skillList();
        const ProfileChecks checks = evaluateProfile(s, resume);

        v->addWidget(Theme::pill(checks.isVerified ? "Profile Verified" : "Verification Pending",
                                 checks.isVerified ? "success" : "warning"), 0, Qt::AlignHCenter);
        v->addWidget(Theme::divider());

        auto fact = [&](const QString &k, QWidget *val) {
            auto *row = new QHBoxLayout;
            row->setSpacing(10);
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

        v->addWidget(Theme::divider());
        v->addWidget(Theme::metricRow("Profile completeness",
                                      !checks.hasResume ? "Upload a resume & complete profile steps"
                                                        : QFileInfo(resume).fileName().isEmpty()
                                                            ? "Resume uploaded to Documents"
                                                            : "Resume: " + QFileInfo(resume).fileName(),
                                      QString("%1%").arg(checks.completenessPct), checks.completenessPct, "forest"));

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
            } else {
                auto *pendingLbl = Theme::label("Pending", "muted");
                pendingLbl->setStyleSheet("color:#F59E0B; font-size:10px; font-weight:700;");
                row->addWidget(pendingLbl);
            }
            v->addWidget(item);
        };
        addCheckItem("Academic & Roll No details", checks.hasBasics, "Edit", [this, s]() { editProfile(s); });
        addCheckItem("Technical skills listed", checks.hasSkills, "Add", [this, s]() { editProfile(s); });
        addCheckItem("Resume uploaded", checks.hasResume, "Upload", [this]() { uploadResume(); });
        addCheckItem("Projects & portfolio links", checks.hasPortfolio, "Add", [this, s]() { editProfile(s); });
        addCheckItem("Placement office verification", checks.isVerified, "", nullptr);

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
            auto *actionsGrid = new Theme::ResponsiveGrid(140, 10);
            auto *uploadBtn = Theme::button("Upload Resume", "primary");
            auto *editBtn = Theme::button("Edit Profile", "soft");
            auto *vaultBtn = Theme::button("Document Vault", "soft");
            auto *studioBtn = Theme::button("Resume Studio →", "ghost");
            for (QPushButton *btn : { uploadBtn, editBtn, vaultBtn, studioBtn })
                btn->setMinimumHeight(38);
            QObject::connect(uploadBtn, &QPushButton::clicked, this, [this]() { uploadResume(); });
            QObject::connect(editBtn, &QPushButton::clicked, this, [this, s]() { editProfile(s); });
            QObject::connect(vaultBtn, &QPushButton::clicked, this, [this]() {
                if (ctx.navigate) ctx.navigate("Documents");
            });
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

            auto *itemCard = new StudentClickableFrame(
                [this, a, pkg]() { applicationDetails(a, pkg); });
            itemCard->setObjectName("studentApplicationCard");
            itemCard->setAttribute(Qt::WA_StyledBackground, true);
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
                auto *msg = Theme::label("Offer extended — respond and view offer details", "value", nullptr, true);
                auto *accept = Theme::button("Accept Offer", "primary");
                auto *decline = Theme::button("Decline Offer", "danger");
                QObject::connect(accept, &QPushButton::clicked, this, [this, a]() {
                    if (QMessageBox::question(this, "Accept offer",
                        QString("Accept the offer from %1? Other open applications will close.").arg(a.company))
                        == QMessageBox::Yes && ctx.store->acceptOffer(email, a.company, a.role)) {
                        if (generateOfferLetter(a))
                            Theme::toast(this, "Offer accepted. Your placement offer record is in Documents.");
                        else
                            QMessageBox::warning(this, "Offer accepted",
                                "Your offer was accepted, but the offer document could not be saved.");
                    }
                });
                QObject::connect(decline, &QPushButton::clicked, this, [this, a]() {
                    if (QMessageBox::question(this, "Decline offer",
                            QString("Decline the offer from %1 for %2?").arg(a.company, a.role))
                            == QMessageBox::Yes &&
                        ctx.store->declineOffer(email, a.company, a.role))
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

    void applicationDetails(const Application &application, const QString &ctc) {
        QDialog dialog(this);
        dialog.setWindowTitle("Application details");
        dialog.resize(640, 430);
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(Theme::sectionHead(application.company, application.role));

        auto *details = new QFormLayout;
        const QDateTime applied = QDateTime::fromString(application.appliedAt, Qt::ISODateWithMs);
        const QDateTime appliedFallback = applied.isValid()
            ? applied : QDateTime::fromString(application.appliedAt, Qt::ISODate);
        details->addRow("Company", Theme::label(application.company, "value"));
        details->addRow("Role", Theme::label(application.role, "value"));
        details->addRow("Application date", Theme::label(
            appliedFallback.isValid() ? appliedFallback.date().toString("dd MMM yyyy")
                                      : QStringLiteral("Date not recorded"), "value"));
        details->addRow("Status", Theme::statusPill(application.status));
        const QString resolvedCtc = ctc.isEmpty() ? application.offerCtc : ctc;
        details->addRow("CTC", Theme::label(resolvedCtc.isEmpty() ? QStringLiteral("Not listed") : resolvedCtc, "value"));
        layout->addLayout(details);
        layout->addWidget(Theme::label("Recruitment timeline", "h3"));

        const QString status = application.status.toCaseFolded();
        int current = 0;
        if (status.contains("accepted") || status.contains("declined")) current = 5;
        else if (status.contains("offer")) current = 4;
        else if (status.contains("hr")) current = 3;
        else if (status.contains("technical") || status.contains("interview")) current = 2;
        else if (status.contains("aptitude") || status.contains("test") ||
                 status.contains("shortlist")) current = 1;
        const QStringList stages = { "Application\nSubmitted", "Aptitude", "Technical",
                                     "HR", "Offer Extended", "Accepted / Declined" };
        auto *timeline = new QHBoxLayout;
        timeline->setSpacing(4);
        for (int i = 0; i < stages.size(); ++i) {
            const QString tone = i < current ? QStringLiteral("success")
                                : i == current ? QStringLiteral("info")
                                               : QStringLiteral("neutral");
            auto *stage = Theme::pill(stages[i], tone);
            stage->setMinimumWidth(76);
            stage->setMinimumHeight(34);
            stage->setToolTip(i < current ? "Completed" : i == current ? "Current stage" : "Upcoming");
            timeline->addWidget(stage);
            if (i + 1 < stages.size())
                timeline->addWidget(Theme::label("→", "muted"));
        }
        layout->addLayout(timeline);

        if (application.stage() == 3) {
            auto *offer = subCard();
            auto *offerLayout = Theme::vbox(offer, 14, 8);
            offerLayout->addWidget(Theme::label("Offer details", "h3"));
            offerLayout->addWidget(Theme::label(
                QString("%1 · %2 · %3").arg(application.company, application.role,
                    resolvedCtc.isEmpty() ? QStringLiteral("CTC not listed") : resolvedCtc), "value", nullptr, true));
            const QString offerState = application.offerDecision.isEmpty()
                ? QStringLiteral("Please review the offer and choose whether to accept or decline.")
                : QString("Your response: %1").arg(application.offerDecision);
            offerLayout->addWidget(Theme::label(offerState, "muted", nullptr, true));
            layout->addWidget(offer);
        }

        auto *buttons = new QHBoxLayout;
        if (application.stage() == 3 && application.offerDecision.isEmpty()) {
            auto *accept = Theme::button("Accept Offer", "primary");
            auto *decline = Theme::button("Decline Offer", "danger");
            buttons->addWidget(accept);
            buttons->addWidget(decline);
            connect(accept, &QPushButton::clicked, &dialog, [this, &dialog, application]() {
                if (QMessageBox::question(&dialog, "Accept offer",
                        QString("Accept the offer from %1? Other open applications will close.")
                            .arg(application.company)) != QMessageBox::Yes) return;
                if (!ctx.store->acceptOffer(email, application.company, application.role)) {
                    QMessageBox::warning(&dialog, "Offer not accepted",
                                         "The offer could not be accepted. It may have already changed.");
                    return;
                }
                if (!generateOfferLetter(application))
                    QMessageBox::warning(&dialog, "Offer accepted",
                        "Your offer was accepted, but the offer document could not be saved.");
                else
                    Theme::toast(this, "Offer accepted. Your placement offer record is in Documents.");
                dialog.accept();
            });
            connect(decline, &QPushButton::clicked, &dialog, [this, &dialog, application]() {
                if (QMessageBox::question(&dialog, "Decline offer",
                        QString("Decline the offer from %1 for %2?")
                            .arg(application.company, application.role)) != QMessageBox::Yes) return;
                if (!ctx.store->declineOffer(email, application.company, application.role)) {
                    QMessageBox::warning(&dialog, "Offer not declined",
                                         "The offer could not be declined. It may have already changed.");
                    return;
                }
                Theme::toast(this, "Offer declined");
                dialog.accept();
            });
        }
        buttons->addStretch();
        auto *close = Theme::button("Close", "ghost");
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        buttons->addWidget(close);
        layout->addLayout(buttons);
        dialog.exec();
    }

    void quickApply(const Company &drive) {
        const auto currentStudent = ctx.store->findStudent(email);
        const auto currentDrive = ctx.store->findDrive(drive.getName(), drive.getJobRole());
        if (!currentStudent || !currentDrive) {
            QMessageBox::warning(this, "Drive unavailable",
                                 "The student profile or drive could not be loaded.");
            return;
        }
        const Student &candidate = *currentStudent;
        const Company &record = *currentDrive;
        const QString eligibility = ctx.store->eligibilityForDrive(
            email, record.getName(), record.getJobRole());
        const bool duplicate = ctx.store->hasApplied(
            candidate.getName(), record.getName(), record.getJobRole());

        QDialog dialog(this);
        dialog.setWindowTitle("Quick Apply");
        dialog.resize(560, 500);
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(Theme::sectionHead(record.getName(), record.getJobRole()));
        auto *summary = subCard();
        auto *summaryLayout = Theme::vbox(summary, 14, 8);
        summaryLayout->addWidget(Theme::label("Offered CTC  ·  " + Fmt::lpa(record.lpa()), "value"));
        if (!record.getJobDescription().trimmed().isEmpty())
            summaryLayout->addWidget(Theme::label(record.getJobDescription(), "muted", nullptr, true));
        layout->addWidget(summary);

        auto *resume = new QComboBox;
        QVector<VaultDocument> resumeDocuments;
        for (const VaultDocument &document : ctx.store->studentDocuments(email)) {
            if (document.category != "Resume") continue;
            resumeDocuments.append(document);
            resume->addItem(document.name, document.id);
        }
        if (resumeDocuments.isEmpty()) {
            resume->addItem("No resume uploaded");
            resume->setEnabled(false);
        }
        auto *form = new QFormLayout;
        form->addRow("Selected resume version", resume);
        form->addRow("Academic record / CGPA", Theme::label(
            candidate.cgpaValue() >= 0
                ? QString("%1 / 10 · drive minimum %2").arg(candidate.getCgpa(),
                    record.getMinCgpa().isEmpty() ? QStringLiteral("not specified") : record.getMinCgpa())
                : QStringLiteral("CGPA not recorded"), "value"));
        form->addRow("Branch eligibility", Theme::label(
            record.getAllowedBranches().isEmpty()
                ? QString("%1 · all branches").arg(candidate.branch())
                : QString("%1 · eligible branches: %2").arg(candidate.branch(), record.getAllowedBranches()),
            "value", nullptr, true));
        form->addRow("Backlog requirements", Theme::label(
            candidate.getBacklogs() == 0 ? QStringLiteral("No active backlogs · meets requirement")
                                         : QString("%1 active backlog(s) · no active backlogs allowed")
                                               .arg(candidate.getBacklogs()),
            "value", nullptr, true));
        const QString otherCriteria = record.getEligibility().trimmed().isEmpty()
            ? QStringLiteral("Current graduating batch and campus placement policy apply.")
            : record.getEligibility();
        form->addRow("Other criteria", Theme::label(otherCriteria, "muted", nullptr, true));
        layout->addLayout(form);

        QString reason = eligibility;
        if (duplicate) reason = "You have already applied to this drive.";
        else if (reason.isEmpty() && resumeDocuments.isEmpty())
            reason = "Upload a resume in Documents before applying.";
        auto *eligibilityLabel = Theme::label(
            reason.isEmpty() ? QStringLiteral("Eligible to apply") : reason,
            reason.isEmpty() ? "success" : "warning", nullptr, true);
        eligibilityLabel->setObjectName("quickApplyEligibility");
        layout->addWidget(eligibilityLabel);

        auto *buttons = new QHBoxLayout;
        buttons->addStretch();
        auto *cancel = Theme::button("Cancel", "ghost");
        auto *submit = Theme::button("Confirm Application", "primary");
        submit->setObjectName("quickApplySubmit");
        submit->setEnabled(reason.isEmpty());
        buttons->addWidget(cancel);
        buttons->addWidget(submit);
        layout->addLayout(buttons);
        connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(submit, &QPushButton::clicked, &dialog, [this, &dialog, &candidate, &record, resume]() {
            if (QMessageBox::question(&dialog, "Submit application",
                    QString("Apply to %1 for %2 using %3?")
                        .arg(record.getName(), record.getJobRole(), resume->currentText()))
                    != QMessageBox::Yes) return;
            Application application{ candidate.getName(), record.getName(),
                                     record.getJobRole(), "Applied" };
            application.resumeDocumentId = resume->currentData().toLongLong();
            if (!ctx.store->addApplication(application)) {
                QMessageBox::warning(&dialog, "Application not submitted",
                    "The application could not be saved. Check your eligibility or whether you already applied.");
                return;
            }
            dialog.accept();
            Theme::toast(this, QString("Application submitted to %1").arg(record.getName()));
        });
        dialog.exec();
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
            apply->setObjectName("quickApplyButton");
            const Student me = s;
            QObject::connect(apply, &QPushButton::clicked, this, [this, d]() {
                quickApply(d);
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
        if (!ctx.store->addStudentDocument(email, QFileInfo(path).fileName(), contents, "Resume")) {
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

    bool generateOfferLetter(const Application &application) {
        QByteArray contents;
        QBuffer buffer(&contents);
        if (!buffer.open(QIODevice::WriteOnly)) return false;
        {
            QPdfWriter pdf(&buffer);
            pdf.setTitle("PlaceBridge placement offer record");
            pdf.setPageMargins(QMarginsF(15, 15, 15, 15));
            QTextDocument doc;
            doc.setHtml(QString("<h1>Placement Offer Acceptance Record</h1><p>Student: %1</p>"
                                "<p>Company: %2</p><p>Role: %3</p><p>Status: Accepted</p>"
                                "<p>This record confirms the student's acceptance of the offer.</p>")
                            .arg(application.student.toHtmlEscaped(), application.company.toHtmlEscaped(),
                                 application.role.toHtmlEscaped()));
            doc.print(&pdf);
        }
        buffer.close();
        return ctx.store->addStudentDocument(email,
            QString("%1_Offer_Acceptance.pdf").arg(application.company), contents, "Offer Letter");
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

class StudentDocumentsPage : public Theme::Page {
    Ctx ctx;
    QString email;
    QTableWidget *table = nullptr;

    qint64 selectedDocumentId() const {
        return table && table->currentRow() >= 0 && table->item(table->currentRow(), 0)
            ? table->item(table->currentRow(), 0)->data(Qt::UserRole).toLongLong() : 0;
    }

    std::optional<VaultDocument> selectedDocument() const {
        const qint64 id = selectedDocumentId();
        if (id <= 0) return std::nullopt;
        for (const VaultDocument &document : ctx.store->studentDocuments(email))
            if (document.id == id) return document;
        return std::nullopt;
    }

    void refreshDocuments() {
        const QVector<VaultDocument> documents = ctx.store->studentDocuments(email);
        table->setRowCount(documents.size());
        int offerLetters = 0;
        for (int i = 0; i < documents.size(); ++i) {
            const VaultDocument &document = documents[i];
            if (document.category == "Offer Letter") ++offerLetters;
            auto *name = new QTableWidgetItem(document.name);
            name->setData(Qt::UserRole, document.id);
            table->setItem(i, 0, name);
            table->setItem(i, 1, new QTableWidgetItem(
                QFileInfo(document.name).suffix().isEmpty()
                    ? QStringLiteral("Unknown") : QFileInfo(document.name).suffix().toUpper()));
            table->setItem(i, 2, new QTableWidgetItem(document.category));
            const QDateTime uploaded = QDateTime::fromString(document.uploadedAt, Qt::ISODateWithMs);
            table->setItem(i, 3, new QTableWidgetItem(uploaded.isValid()
                ? uploaded.toLocalTime().toString("dd MMM yyyy hh:mm")
                : QStringLiteral("Uploaded")));
        }
        table->setVisible(!documents.isEmpty());
        if (documents.isEmpty()) {
            table->setRowCount(0);
            table->setToolTip("Upload your resume, marksheets, or supporting documents.");
        }
        if (offerLetters == 0) {
            offerEmpty->setVisible(true);
            offerEmpty->setText("No offer letter available yet. An offer acceptance record will appear here after you accept an offer.");
        } else {
            offerEmpty->setVisible(false);
        }
        documentsEmpty->setVisible(documents.isEmpty());
    }

    QLabel *offerEmpty = nullptr;
    QWidget *documentsEmpty = nullptr;

    void uploadDocument() {
        const QStringList categories = { "Resume", "Academic Marksheet", "Semester Marksheet",
                                         "Supporting Document" };
        bool ok = false;
        const QString category = QInputDialog::getItem(
            this, "Document category", "Choose a document type:", categories, 0, false, &ok);
        if (!ok) return;
        const QString path = QFileDialog::getOpenFileName(
            this, "Upload document", QDir::homePath(), "All files (*.*)");
        if (path.isEmpty()) return;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            QMessageBox::critical(this, "Upload failed", file.errorString());
            return;
        }
        const QByteArray contents = file.readAll();
        if (!ctx.store->addStudentDocument(email, QFileInfo(path).fileName(), contents, category)) {
            QMessageBox::warning(this, "Upload failed",
                "The document could not be saved. Files must be non-empty and no larger than 25 MB.");
            return;
        }
        Theme::toast(this, "Document uploaded");
    }

    void openSelected() {
        const auto document = selectedDocument();
        if (!document) {
            QMessageBox::information(this, "Select a document", "Choose a document first.");
            return;
        }
        const QString directory = QDir(QStandardPaths::writableLocation(
            QStandardPaths::TempLocation)).filePath("PlaceBridgeDocuments");
        if (!QDir().mkpath(directory)) {
            QMessageBox::critical(this, "Open failed", "Could not create a temporary folder.");
            return;
        }
        const QString path = QDir(directory).filePath(
            QString::number(document->id) + "_" + QFileInfo(document->name).fileName());
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(document->content) != document->content.size() ||
            !file.commit()) {
            QMessageBox::critical(this, "Open failed", "Could not stage this document for viewing.");
            return;
        }
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
            QMessageBox::warning(this, "Open failed",
                "No application is associated with this file type.");
    }

    void downloadSelected() {
        const auto document = selectedDocument();
        if (!document) {
            QMessageBox::information(this, "Select a document", "Choose a document first.");
            return;
        }
        const QString destination = QFileDialog::getSaveFileName(
            this, "Download document",
            QDir(QDir::homePath()).filePath(QFileInfo(document->name).fileName()),
            "All files (*.*)");
        if (destination.isEmpty()) return;
        QSaveFile file(destination);
        if (!file.open(QIODevice::WriteOnly) ||
            file.write(document->content) != document->content.size() || !file.commit()) {
            QMessageBox::critical(this, "Download failed", file.errorString());
            return;
        }
        Theme::toast(this, "Document downloaded");
    }

    void deleteSelected() {
        const auto document = selectedDocument();
        if (!document) {
            QMessageBox::information(this, "Select a document", "Choose a document first.");
            return;
        }
        if (QMessageBox::question(this, "Delete document",
                QString("Permanently delete %1?").arg(document->name)) != QMessageBox::Yes) return;
        if (!ctx.store->deleteStudentDocument(email, document->id)) {
            QMessageBox::warning(this, "Delete failed", "The document could not be deleted.");
            return;
        }
        Theme::toast(this, "Document deleted");
    }

public:
    explicit StudentDocumentsPage(const Ctx &context) : ctx(context) {
        setObjectName("studentDocumentsPage");
        if (auto *student = dynamic_cast<Student *>(ctx.user)) email = student->getEmail();
        lay->addWidget(Theme::hero("Document Centre", "Documents",
            "Manage resume versions, academic records, supporting documents, and offer files."));

        auto *card = new QFrame;
        card->setObjectName("studentGlassCard");
        card->setAttribute(Qt::WA_StyledBackground, true);
        auto *layout = Theme::vbox(card, 20, 12);
        auto *upload = Theme::button("Upload Document", "primary");
        connect(upload, &QPushButton::clicked, this, [this]() { uploadDocument(); });
        layout->addWidget(Theme::sectionHead("My Documents", "Stored securely in your PlaceBridge account.", upload));

        table = new QTableWidget(0, 4);
        table->setHorizontalHeaderLabels({ "Filename", "File type", "Category", "Upload status" });
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
        documentsEmpty = Theme::emptyState("No documents uploaded yet",
            "Upload your resume, academic marksheets, or supporting documents to get started.");
        offerEmpty = Theme::label({}, "muted", nullptr, true);
        offerEmpty->setObjectName("offerLetterEmptyState");
        auto *actions = new QHBoxLayout;
        auto *view = Theme::button("View", "soft");
        auto *download = Theme::button("Download", "soft");
        auto *remove = Theme::button("Delete", "danger");
        connect(view, &QPushButton::clicked, this, [this]() { openSelected(); });
        connect(download, &QPushButton::clicked, this, [this]() { downloadSelected(); });
        connect(remove, &QPushButton::clicked, this, [this]() { deleteSelected(); });
        actions->addWidget(view);
        actions->addWidget(download);
        actions->addWidget(remove);
        actions->addStretch();
        layout->addWidget(table);
        layout->addWidget(documentsEmpty);
        layout->addWidget(Theme::label("Offer Letters", "h3"));
        layout->addWidget(offerEmpty);
        layout->addLayout(actions);
        lay->addWidget(card);
        lay->addStretch();
        refreshDocuments();
    }
};

class InterviewPrepPage : public Theme::Page {
    Ctx ctx;
    QString email;
    QBoxLayout *workspaceLayout = nullptr;
    QBoxLayout *pageHeaderLayout = nullptr;
    QFrame *readinessCard = nullptr;
    QProgressBar *progress = nullptr;
    QLabel *progressLabel = nullptr;
    QLabel *progressHeadline = nullptr;
    QLabel *practicedBadge = nullptr;
    QVector<QFrame *> checklistRows;
    QVector<QLabel *> checklistStates;
    QStringList checklistKeys;
    QTabWidget *companyTabs = nullptr;
    QLineEdit *searchFilter = nullptr;
    QString activeCategory = QStringLiteral("All");

    struct QuestionRowMeta {
        int tabIndex = 0;
        QString company;
        QString section;
        QString question;
        int sectionIndex = 0;
        QFrame *accordion = nullptr;
        QToolButton *heading = nullptr;
        QWidget *questionList = nullptr;
        QFrame *row = nullptr;
        QLabel *badge = nullptr;
    };
    QVector<QuestionRowMeta> allQuestions;

    static bool matchesCompany(const QString &activeCompany, const QString &company) {
        if (activeCompany.compare(company, Qt::CaseInsensitive) == 0) return true;
        if (company == "TCS" && (activeCompany.startsWith("TCS", Qt::CaseInsensitive) ||
                                 activeCompany.contains("Tata Consultancy", Qt::CaseInsensitive)))
            return true;
        return activeCompany.contains(company, Qt::CaseInsensitive);
    }

    QString practiceSettingsKey(const QString &company, const QString &question) const {
        const QString seed = email.trimmed().toLower() + QLatin1Char('|') +
                             company.trimmed().toLower() + QLatin1Char('|') + question.trimmed();
        const QByteArray digest = QCryptographicHash::hash(seed.toUtf8(), QCryptographicHash::Sha256).toHex();
        return QStringLiteral("drafts/") + QString::fromLatin1(digest);
    }

    QString savedDraft(const QString &company, const QString &question) const {
        QSettings settings("PlaceBridge", "InterviewPrep");
        return settings.value(practiceSettingsKey(company, question)).toString();
    }

    void saveDraft(const QString &company, const QString &question, const QString &text) const {
        QSettings settings("PlaceBridge", "InterviewPrep");
        const QString key = practiceSettingsKey(company, question);
        if (text.trimmed().isEmpty()) settings.remove(key);
        else settings.setValue(key, text);
    }

    static bool isPracticedDraft(const QString &text) {
        return text.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts).size() >= 5;
    }

    void updatePracticedSummary() {
        int practiced = 0;
        for (const QuestionRowMeta &meta : allQuestions) {
            const bool done = isPracticedDraft(savedDraft(meta.company, meta.question));
            if (done) ++practiced;
            if (meta.badge) {
                meta.badge->setText(done ? QStringLiteral("Practiced ✓")
                    : meta.sectionIndex == 3 ? QStringLiteral("FAQ") : QStringLiteral("Practice"));
                meta.badge->setProperty("tone", done ? QStringLiteral("success") : QStringLiteral("info"));
                meta.badge->style()->unpolish(meta.badge);
                meta.badge->style()->polish(meta.badge);
            }
        }
        if (practicedBadge)
            practicedBadge->setText(QString("%1 / %2 questions practiced").arg(practiced).arg(allQuestions.size()));
    }

    void applyQuestionFilters() {
        const QString query = searchFilter ? searchFilter->text().trimmed().toCaseFolded() : QString();
        struct SectionStats { int visible = 0; QToolButton *heading = nullptr; QFrame *accordion = nullptr; };
        QHash<QFrame *, SectionStats> perAccordion;
        for (const QuestionRowMeta &meta : allQuestions) {
            auto &st = perAccordion[meta.accordion];
            st.heading = meta.heading;
            st.accordion = meta.accordion;

            const bool catMatch = activeCategory == QStringLiteral("All") ||
                                  (activeCategory == QStringLiteral("FAQ")
                                      ? meta.section.contains("Frequently", Qt::CaseInsensitive)
                                      : meta.section.compare(activeCategory, Qt::CaseInsensitive) == 0);
            const bool textMatch = query.isEmpty() ||
                                   meta.question.toCaseFolded().contains(query) ||
                                   meta.section.toCaseFolded().contains(query);
            const bool show = catMatch && textMatch;
            if (meta.row) meta.row->setVisible(show);
            if (show) ++st.visible;
        }
        for (auto it = perAccordion.begin(); it != perAccordion.end(); ++it) {
            const SectionStats &st = it.value();
            if (st.accordion) st.accordion->setVisible(st.visible > 0);
            if (st.visible > 0 && (!query.isEmpty() || activeCategory != QStringLiteral("All")) && st.heading)
                st.heading->setChecked(true);
        }
    }

    static QString frameworkTipFor(const QString &section) {
        if (section.contains("HR", Qt::CaseInsensitive))
            return QStringLiteral("STAR Framework: Situation -> Task -> Action (what YOU did) -> Result (measurable outcome). Target ~2 min.");
        if (section.contains("Technical", Qt::CaseInsensitive))
            return QStringLiteral("Technical Flow: Clarify constraints -> Brute-force idea -> Optimal approach & Big-O -> Edge cases & tests. Target ~5 min.");
        if (section.contains("Aptitude", Qt::CaseInsensitive))
            return QStringLiteral("Aptitude Flow: Write known variables -> Choose formula/ratio -> Solve cleanly -> Sanity-check units & bounds.");
        return QStringLiteral("Keep answers concise, specific to the role description, and tied to your real project experience.");
    }

    static QVector<QPair<QString, QStringList>> questionsFor(const QString &company) {
        if (company == "TCS") return {
            { "Aptitude", { "How would you solve a time-and-work problem with different individual rates?",
                            "What is the probability of drawing two red balls without replacement?",
                            "How do you quickly identify the next term in a number series?" } },
            { "Technical", { "Explain OOP principles with an example from a project.",
                             "How do arrays differ from linked lists in time and memory?",
                             "Describe the phases of the software development life cycle." } },
            { "HR", { "Tell me about a time you adapted to a team decision.",
                      "How do you handle relocation or a change in project assignment?",
                      "What are your strengths and one area you are improving?" } },
            { "Frequently Asked Questions", { "What does the TCS role and training period involve?",
                                               "How are project and location preferences considered?",
                                               "What should I bring to the interview?" } }
        };
        if (company == "Infosys") return {
            { "Aptitude", { "How would you compare two ratios and find the missing term?",
                            "A train crosses a platform in a given time; how do you calculate its speed?",
                            "How do you approach a data-interpretation question under time pressure?" } },
            { "Technical", { "Explain abstraction and interfaces in a language you know.",
                             "What is the difference between a process and a thread?",
                             "Walk through a project challenge and how you tested your solution." } },
            { "HR", { "Why are you interested in Infosys and this role?",
                      "Describe a situation where you received constructive feedback.",
                      "How do you prioritize when two deadlines conflict?" } },
            { "Frequently Asked Questions", { "What are the stages of the Infosys hiring process?",
                                               "How should I prepare to discuss my projects?",
                                               "Which documents are commonly requested?" } }
        };
        if (company == "Accenture") return {
            { "Aptitude", { "How do you estimate a percentage change across two periods?",
                            "What information would you use to interpret a chart accurately?",
                            "How would you prioritize tasks in a short case exercise?" } },
            { "Technical", { "How would you explain cloud computing to a non-technical client?",
                             "Describe a database query or API you built and its trade-offs.",
                             "How do you investigate a production issue methodically?" } },
            { "HR", { "Tell me about a time you worked with people who had different viewpoints.",
                      "How would you clarify an ambiguous client requirement?",
                      "Why does consulting and technology work interest you?" } },
            { "Frequently Asked Questions", { "What capabilities does the role focus on?",
                                               "How can I structure a concise case-study answer?",
                                               "What should I know about team collaboration?" } }
        };
        if (company == "Wipro") return {
            { "Aptitude", { "How would you solve a distance-speed-time question with changing speeds?",
                            "How do you calculate compound interest over multiple periods?",
                            "What is your approach to a timed logical-reasoning puzzle?" } },
            { "Technical", { "Compare SQL joins and explain when you would use each.",
                             "What are common causes of a failed deployment?",
                             "Explain one programming concept using a practical example." } },
            { "HR", { "What motivates you to begin your career at Wipro?",
                      "Describe a time you learned a new tool quickly.",
                      "How do you respond when a teammate disagrees with your approach?" } },
            { "Frequently Asked Questions", { "What technical topics should I revise for this role?",
                                               "How can I explain my contribution to a group project?",
                                               "What interview documents should I keep ready?" } }
        };
        if (company == "Amazon") return {
            { "Aptitude", { "Estimate throughput and peak storage for a campus drive registration surge.",
                            "How do you break down latency percentiles (p50 vs p99) under load?",
                            "Analyze a conditional probability bug-triage scenario step by step." } },
            { "Technical", { "Design an LRU cache supporting O(1) get and put operations.",
                             "Find the lowest common ancestor in a binary tree and discuss space complexity.",
                             "Explain database indexing trade-offs between read speed and write overhead." } },
            { "HR", { "Tell me about a time you took ownership when something broke outside your scope.",
                      "Describe a situation where you disagreed with a peer and relied on data.",
                      "Share a project where you simplified a complex design for the end user." } },
            { "Frequently Asked Questions", { "How heavily do Amazon interviews weigh Leadership Principles?",
                                               "Should I start with brute force before optimizing code?",
                                               "What follow-up questions highlight Customer Obsession?" } }
        };
        if (company == "Microsoft") return {
            { "Aptitude", { "How do you reason through edge cases in state-machine word problems?",
                            "Analyze time-zone synchronization edge cases across distributed clients.",
                            "Estimate memory footprint of storing 10M short strings in memory." } },
            { "Technical", { "Detect a cycle in a directed graph and explain DFS coloring vs Kahn's algorithm.",
                             "Design a thread-safe producer-consumer queue using mutexes and condition variables.",
                             "Explain virtual memory paging, page faults, and TLB hits clearly." } },
            { "HR", { "Describe a time you mentored or helped unblock a teammate.",
                      "How do you turn an ambiguous problem statement into concrete milestones?",
                      "Tell me about a mistake you caught early through testing or code review." } },
            { "Frequently Asked Questions", { "How does Microsoft evaluate coding clarity alongside optimality?",
                                               "What system design basics are expected for new-grad SDE roles?",
                                               "How should I frame growth mindset examples?" } }
        };
        if (company == "Google") return {
            { "Aptitude", { "Analyze expected runtime for randomized quickselect on large datasets.",
                            "Evaluate combinatorics bounds on graph path counts with constraints.",
                            "Work through invariant-based correctness checks for greedy algorithms." } },
            { "Technical", { "Given intervals and queries, design an efficient sweep-line or binary-search solution.",
                             "Explain shortest paths in weighted vs unweighted graphs (BFS, Dijkstra, Bellman-Ford).",
                             "Walk through dry-running code on empty, duplicate, and max-bound inputs." } },
            { "HR", { "How do you navigate conflicting feedback during peer design reviews?",
                      "Share a project where you scaled an idea beyond the initial prompt.",
                      "What excites you about building reliable developer or user tooling at scale?" } },
            { "Frequently Asked Questions", { "How is 'Googleyness' evaluated alongside algorithmic problem solving?",
                                               "How should I communicate while thinking during live coding?",
                                               "What complexity details should always be stated unprompted?" } }
        };
        return {
            { "Aptitude", { "How would you identify assumptions in a short reasoning question?",
                            "What is an efficient way to compare percentages in a table?",
                            "How do you manage time across sections in an online assessment?" } },
            { "Technical", { "Explain a recent project and the design choices you made.",
                             "How would you design a reliable service that handles retries?",
                             "How do you choose test cases for a function with boundary inputs?" } },
            { "HR", { QString("Why are you interested in %1 and this opportunity?").arg(company),
                      "Tell me about a time you took ownership of a difficult task.",
                      "How do you keep learning when a project changes direction?" } },
            { "Frequently Asked Questions", { "How should I prepare a concise project walkthrough?",
                                               "Which skills are useful for this role?",
                                               "What should I ask the interviewer at the end?" } }
        };
    }

    void updateProgress(const QHash<QString, bool> &checks) {
        int completed = 0;
        int firstIncomplete = -1;
        for (int i = 0; i < checklistKeys.size(); ++i) {
            const bool done = checks.value(checklistKeys[i], false);
            completed += done;
            if (!done && firstIncomplete < 0) firstIncomplete = i;
            checklistRows[i]->setProperty("done", done);
            checklistRows[i]->style()->unpolish(checklistRows[i]);
            checklistRows[i]->style()->polish(checklistRows[i]);
            checklistStates[i]->setText(done ? QStringLiteral("Done")
                : i == firstIncomplete ? QStringLiteral("In Progress") : QStringLiteral("Pending"));
            checklistStates[i]->setProperty("done", done);
            checklistStates[i]->style()->unpolish(checklistStates[i]);
            checklistStates[i]->style()->polish(checklistStates[i]);
        }
        progress->setValue(qRound(100.0 * completed / 6));
        progressHeadline->setText(QString("%1% Complete · (%2 of 6 steps)")
                                      .arg(qRound(100.0 * completed / 6)).arg(completed));
        progressLabel->setText("Your preparation progress is tracked automatically.");
    }

    void practiceQuestion(const QString &company, const QString &section,
                          const QString &question) {
        QDialog dialog(this);
        dialog.setWindowTitle("Mock Interview Practice");
        dialog.resize(620, 540);
        auto *layout = new QVBoxLayout(&dialog);
        layout->setSpacing(10);
        layout->addWidget(Theme::sectionHead(company + " · " + section,
            "Drafts auto-save locally on this device. No external AI service is contacted."));
        layout->addWidget(Theme::label(question, "h3", nullptr, true));

        auto *tipCard = new QFrame;
        tipCard->setObjectName("studentSubCard");
        tipCard->setAttribute(Qt::WA_StyledBackground, true);
        auto *tipLay = new QVBoxLayout(tipCard);
        tipLay->setContentsMargins(12, 8, 12, 8);
        tipLay->setSpacing(3);
        tipLay->addWidget(Theme::label("RESPONSE FRAMEWORK", "eyebrow"));
        tipLay->addWidget(Theme::label(frameworkTipFor(section), "muted", nullptr, true));
        layout->addWidget(tipCard);

        const int targetSeconds = section.contains("Technical", Qt::CaseInsensitive) ? 300 : 120;
        int elapsedSeconds = 0;
        auto *timerBar = new QHBoxLayout;
        timerBar->setSpacing(8);
        auto *timerLabel = Theme::label(
            QString("Timer: 00:00 / %1:%2").arg(targetSeconds / 60, 2, 10, QLatin1Char('0'))
                .arg(targetSeconds % 60, 2, 10, QLatin1Char('0')), "value");
        auto *timerToggle = Theme::button("Start Timer", "primary");
        auto *timerReset = Theme::button("Reset", "soft");
        timerBar->addWidget(timerLabel, 1);
        timerBar->addWidget(timerToggle);
        timerBar->addWidget(timerReset);
        layout->addLayout(timerBar);

        auto *timer = new QTimer(&dialog);
        timer->setInterval(1000);
        auto refreshTimer = [&]() {
            const int mm = elapsedSeconds / 60;
            const int ss = elapsedSeconds % 60;
            const int tm = targetSeconds / 60;
            const int ts = targetSeconds % 60;
            timerLabel->setText(QString("Timer: %1:%2 / %3:%4%5")
                .arg(mm, 2, 10, QLatin1Char('0')).arg(ss, 2, 10, QLatin1Char('0'))
                .arg(tm, 2, 10, QLatin1Char('0')).arg(ts, 2, 10, QLatin1Char('0'))
                .arg(elapsedSeconds > targetSeconds ? QStringLiteral(" (Over target)") : QString()));
        };
        connect(timer, &QTimer::timeout, &dialog, [&]() {
            ++elapsedSeconds;
            refreshTimer();
        });
        connect(timerToggle, &QPushButton::clicked, &dialog, [&]() {
            if (timer->isActive()) {
                timer->stop();
                timerToggle->setText("Resume Timer");
            } else {
                timer->start();
                timerToggle->setText("Pause Timer");
            }
        });
        connect(timerReset, &QPushButton::clicked, &dialog, [&]() {
            timer->stop();
            elapsedSeconds = 0;
            timerToggle->setText("Start Timer");
            refreshTimer();
        });

        auto *answer = new QTextEdit;
        answer->setPlaceholderText(section.contains("HR", Qt::CaseInsensitive)
            ? "Outline your answer using Situation, Task, Action and Result."
            : "Write down your approach, time/space complexity, assumptions, and final answer.");
        answer->setMinimumHeight(190);
        answer->setPlainText(savedDraft(company, question));

        auto *statusRow = new QHBoxLayout;
        auto *wordCount = Theme::label("0 words · Auto-saved locally", "muted");
        auto updateWords = [answer, wordCount]() {
            const int count = answer->toPlainText().split(
                QRegularExpression("\\s+"), Qt::SkipEmptyParts).size();
            wordCount->setText(QString("%1 words · Auto-saved locally").arg(count));
        };
        updateWords();
        connect(answer, &QTextEdit::textChanged, &dialog,
                [this, company, question, answer, updateWords]() {
            saveDraft(company, question, answer->toPlainText());
            updateWords();
            updatePracticedSummary();
        });
        auto *clearBtn = Theme::button("Clear Draft", "soft");
        connect(clearBtn, &QPushButton::clicked, &dialog, [answer]() { answer->clear(); });
        statusRow->addWidget(wordCount, 1);
        statusRow->addWidget(clearBtn);
        layout->addWidget(answer, 1);
        layout->addLayout(statusRow);

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        layout->addWidget(buttons);
        dialog.exec();
        updatePracticedSummary();
    }

    void startMockPractice() {
        if (!companyTabs) return;
        const QString company = companyTabs->tabText(companyTabs->currentIndex()).section(" · ", 0, 0);
        const auto sections = questionsFor(company);
        if (sections.isEmpty() || sections.first().second.isEmpty()) return;
        practiceQuestion(company, sections.first().first, sections.first().second.first());
    }

    QWidget *buildCompanyTab(const QString &company, bool active, int tabIndex) {
        auto *tab = new QWidget;
        auto *tabLayout = new QVBoxLayout(tab);
        tabLayout->setContentsMargins(2, 8, 2, 2);
        tabLayout->setSpacing(10);
        tabLayout->addWidget(Theme::sectionHead(
            company + " Placement Question Bank",
            "Aptitude · Technical · HR · Frequently Asked Questions"));
        if (active)
            tabLayout->addWidget(Theme::pill("Active application · prioritize this preparation", "success"),
                                 0, Qt::AlignLeft);

        const auto sections = questionsFor(company);
        for (int sectionIndex = 0; sectionIndex < sections.size(); ++sectionIndex) {
            const auto &section = sections[sectionIndex];
            auto *accordion = new QFrame;
            accordion->setObjectName("interviewPrepAccordion");
            accordion->setAttribute(Qt::WA_StyledBackground, true);
            auto *accordionLayout = new QVBoxLayout(accordion);
            accordionLayout->setContentsMargins(0, 0, 0, 0);
            accordionLayout->setSpacing(0);
            auto *heading = new QToolButton;
            heading->setObjectName("interviewPrepAccordionHeader");
            heading->setText(section.first + QString(" (%1)").arg(section.second.size()));
            heading->setCheckable(true);
            heading->setChecked(sectionIndex == 0);
            heading->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            heading->setArrowType(sectionIndex == 0 ? Qt::DownArrow : Qt::RightArrow);
            heading->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            auto *questionList = new QWidget;
            questionList->setObjectName("interviewPrepQuestionList");
            auto *questionLayout = new QVBoxLayout(questionList);
            questionLayout->setContentsMargins(10, 4, 10, 8);
            questionLayout->setSpacing(6);
            for (int i = 0; i < section.second.size(); ++i) {
                auto *questionRow = new QFrame;
                questionRow->setObjectName("interviewPrepQuestionRow");
                auto *rowLayout = new QHBoxLayout(questionRow);
                rowLayout->setContentsMargins(8, 7, 8, 7);
                rowLayout->setSpacing(8);
                auto *question = Theme::label(
                    QString("Q%1. %2").arg(i + 1).arg(section.second[i]), "muted", nullptr, true);
                question->setWordWrap(true);
                auto *badge = Theme::pill(sectionIndex == 3
                    ? QStringLiteral("FAQ") : QStringLiteral("Practice"), "info");
                auto *practice = Theme::button("Practice", "soft");
                practice->setMinimumSize(76, 32);
                connect(practice, &QPushButton::clicked, this,
                    [this, company, sectionName = section.first, prompt = section.second[i]]() {
                        practiceQuestion(company, sectionName, prompt);
                    });
                rowLayout->addWidget(question, 1);
                rowLayout->addWidget(badge);
                rowLayout->addWidget(practice);
                questionLayout->addWidget(questionRow);

                allQuestions.append({ tabIndex, company, section.first, section.second[i],
                                      sectionIndex, accordion, heading, questionList, questionRow, badge });
            }
            questionList->setVisible(sectionIndex == 0);
            connect(heading, &QToolButton::toggled, accordion, [heading, questionList](bool expanded) {
                heading->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
                questionList->setVisible(expanded);
            });
            accordionLayout->addWidget(heading);
            accordionLayout->addWidget(questionList);
            tabLayout->addWidget(accordion);
        }
        tabLayout->addStretch();
        auto *scroll = new QScrollArea;
        scroll->setObjectName("interviewPrepCompanyScroll");
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setWidget(tab);
        return scroll;
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        Theme::Page::resizeEvent(event);
        if (pageHeaderLayout)
            pageHeaderLayout->setDirection(width() < 720
                ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        if (workspaceLayout) {
            readinessCard->setMaximumWidth(width() < 980 ? QWIDGETSIZE_MAX : 360);
            workspaceLayout->setDirection(width() < 980
                ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        }
    }

public:
    explicit InterviewPrepPage(const Ctx &context) : ctx(context) {
        setObjectName("studentInterviewPrepPage");
        if (auto *student = dynamic_cast<Student *>(ctx.user)) email = student->getEmail();
        lay->setSpacing(14);
        auto *pageHeader = new QWidget;
        pageHeaderLayout = new QBoxLayout(QBoxLayout::LeftToRight, pageHeader);
        pageHeaderLayout->setContentsMargins(0, 0, 0, 0);
        pageHeaderLayout->setSpacing(12);
        auto *titleCol = new QVBoxLayout;
        titleCol->setContentsMargins(0, 0, 0, 0);
        titleCol->setSpacing(4);
        titleCol->addWidget(Theme::label("INTERVIEW READINESS & QUESTION BANK", "eyebrow"));
        titleCol->addWidget(Theme::sectionHead("Interview Prep",
            "Track readiness, rehearse with a timed coach, and review company-specific questions."));
        pageHeaderLayout->addLayout(titleCol, 1);
        practicedBadge = Theme::pill("0 / 0 questions practiced", "info");
        practicedBadge->setObjectName("interviewPrepPracticedBadge");
        pageHeaderLayout->addWidget(practicedBadge, 0, Qt::AlignVCenter);
        auto *headerPractice = Theme::button("Practice Mock Interview", "primary");
        headerPractice->setObjectName("startMockInterviewHeader");
        pageHeaderLayout->addWidget(headerPractice);
        lay->addWidget(pageHeader);
        const QHash<QString, bool> saved = ctx.store->interviewPrepChecklist(email);
        struct ChecklistStep {
            QString key;
            QString title;
            QString description;
        };
        const QVector<ChecklistStep> steps = {
            { "resume_reviewed", "Resume reviewed", "Tailored for your target roles" },
            { "documents_ready", "Interview documents ready", "Resume, marksheets and ID uploaded" },
            { "aptitude_completed", "Aptitude practice completed", "Quantitative and logical reasoning" },
            { "technical_revised", "Technical concepts revised", "DSA, OOP, SQL and operating systems" },
            { "hr_prepared", "HR questions prepared", "Common behavioral and situational prompts" },
            { "company_researched", "Company research completed", "Review the role, company and drive" }
        };
        auto *workspace = new QWidget;
        workspace->setObjectName("interviewPrepWorkspace");
        workspaceLayout = new QBoxLayout(QBoxLayout::LeftToRight, workspace);
        workspaceLayout->setContentsMargins(0, 0, 0, 0);
        workspaceLayout->setSpacing(14);

        readinessCard = new QFrame;
        readinessCard->setObjectName("interviewPrepReadinessCard");
        readinessCard->setAttribute(Qt::WA_StyledBackground, true);
        readinessCard->setMinimumWidth(280);
        readinessCard->setMaximumWidth(360);
        readinessCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto *readiness = Theme::vbox(readinessCard, 16, 10);
        readiness->addWidget(Theme::sectionHead("Readiness Checklist",
            "Preparation progress updates automatically."));
        auto *progressPanel = new QFrame;
        progressPanel->setObjectName("interviewPrepProgressPanel");
        auto *progressLayout = Theme::vbox(progressPanel, 12, 8);
        progressHeadline = Theme::label("0% Complete · (0 of 6 steps)", "h3");
        progressHeadline->setObjectName("interviewPrepProgressHeadline");
        progress = new QProgressBar;
        progress->setRange(0, 100);
        progress->setObjectName("interviewPrepProgress");
        progressLabel = Theme::label("Your preparation progress is tracked automatically.", "muted", nullptr, true);
        progressLayout->addWidget(progressHeadline);
        progressLayout->addWidget(progress);
        progressLayout->addWidget(progressLabel);
        readiness->addWidget(progressPanel);

        checklistKeys.reserve(steps.size());
        for (const ChecklistStep &step : steps) {
            checklistKeys.append(step.key);
            auto *row = new QFrame;
            row->setObjectName("interviewPrepChecklistRow");
            row->setAttribute(Qt::WA_StyledBackground, true);
            auto *rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(10, 8, 10, 8);
            rowLayout->setSpacing(9);
            auto *check = new QCheckBox;
            check->setObjectName("interviewPrepCheck_" + step.key);
            check->setChecked(saved.value(step.key, false));
            auto *copy = new QVBoxLayout;
            copy->setSpacing(2);
            copy->addWidget(Theme::label(step.title, "value", nullptr, true));
            copy->addWidget(Theme::label(step.description, "muted", nullptr, true));
            auto *state = Theme::label("Pending", "muted");
            state->setObjectName("interviewPrepCheckState_" + step.key);
            checklistRows.append(row);
            checklistStates.append(state);
            rowLayout->addWidget(check);
            rowLayout->addLayout(copy, 1);
            rowLayout->addWidget(state);
            readiness->addWidget(row);
            connect(check, &QCheckBox::toggled, this, [this, key = step.key, check](bool done) {
                if (!ctx.store->setInterviewPrepChecklist(email, key, done)) {
                    QMessageBox::warning(this, "Progress not saved",
                                         "Your preparation progress could not be saved.");
                    QSignalBlocker blocker(check);
                    check->setChecked(!done);
                    return;
                }
                updateProgress(ctx.store->interviewPrepChecklist(email));
            });
        }

        auto *practiceCard = new QFrame;
        practiceCard->setObjectName("interviewPrepPracticeCard");
        auto *practiceLayout = new QVBoxLayout(practiceCard);
        practiceLayout->setContentsMargins(12, 10, 12, 10);
        practiceLayout->setSpacing(6);
        practiceLayout->addWidget(Theme::label("Timed Mock Practice", "h3"));
        practiceLayout->addWidget(Theme::label(
            "Launch a timed STAR / technical drill from the selected company tab. Drafts save automatically.",
            "muted", nullptr, true));
        auto *practiceButton = Theme::button("Start Practice", "primary");
        practiceButton->setObjectName("startMockInterview");
        connect(practiceButton, &QPushButton::clicked, this, [this]() { startMockPractice(); });
        practiceLayout->addWidget(practiceButton, 0, Qt::AlignLeft);
        readiness->addWidget(practiceCard);

        QSet<QString> activeCompanies;
        for (const Application &application : ctx.store->applications()) {
            const QString status = application.status.toCaseFolded();
            if (application.status.isEmpty() || status.contains("accepted") ||
                status.contains("declined") || status.contains("rejected") || status.contains("closed"))
                continue;
            activeCompanies.insert(application.company);
        }
        auto *resources = new QFrame;
        resources->setObjectName("interviewPrepResourcesCard");
        resources->setAttribute(Qt::WA_StyledBackground, true);
        resources->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto *resourceLayout = Theme::vbox(resources, 16, 10);
        resourceLayout->addWidget(Theme::sectionHead("Company Preparation",
            "Filter by stage or keyword, and open timed practice on any prompt."));

        auto *filterBar = new QHBoxLayout;
        filterBar->setSpacing(8);
        searchFilter = new QLineEdit;
        searchFilter->setObjectName("interviewPrepSearchFilter");
        searchFilter->setPlaceholderText("Search questions or topics...");
        searchFilter->setClearButtonEnabled(true);
        filterBar->addWidget(searchFilter, 1);

        auto *catGroup = new QButtonGroup(this);
        catGroup->setExclusive(true);
        for (const QString &cat : QStringList{ "All", "Aptitude", "Technical", "HR", "FAQ" }) {
            auto *btn = Theme::button(cat, "soft");
            btn->setCheckable(true);
            btn->setChecked(cat == QStringLiteral("All"));
            btn->setMinimumHeight(32);
            catGroup->addButton(btn);
            filterBar->addWidget(btn);
            connect(btn, &QPushButton::clicked, this, [this, cat]() {
                activeCategory = cat;
                applyQuestionFilters();
            });
        }
        resourceLayout->addLayout(filterBar);
        connect(searchFilter, &QLineEdit::textChanged, this, [this]() { applyQuestionFilters(); });

        companyTabs = new QTabWidget;
        companyTabs->setObjectName("interviewPrepCompanyTabs");
        companyTabs->setUsesScrollButtons(true);
        QStringList companies = { "TCS", "Infosys", "Accenture", "Wipro", "Capgemini" };
        for (const QString &applied : activeCompanies) {
            bool known = false;
            for (const QString &c : companies)
                if (matchesCompany(applied, c)) { known = true; break; }
            if (!known && !applied.trimmed().isEmpty()) companies.append(applied.trimmed());
        }
        int firstActiveIndex = -1;
        for (int idx = 0; idx < companies.size(); ++idx) {
            const QString &company = companies[idx];
            bool active = false;
            for (const QString &applied : activeCompanies)
                active |= matchesCompany(applied, company);
            if (active && firstActiveIndex < 0) firstActiveIndex = idx;
            companyTabs->addTab(buildCompanyTab(company, active, idx),
                                company + (active ? QStringLiteral(" · Active") : QString()));
        }
        if (firstActiveIndex >= 0) companyTabs->setCurrentIndex(firstActiveIndex);
        resourceLayout->addWidget(companyTabs);
        connect(headerPractice, &QPushButton::clicked, this,
                [this]() { startMockPractice(); });

        workspaceLayout->addWidget(readinessCard);
        workspaceLayout->addWidget(resources, 1);
        lay->addWidget(workspace);
        lay->addStretch();
        updateProgress(saved);
        updatePracticedSummary();
        pageHeaderLayout->setDirection(width() < 720
            ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        workspaceLayout->setDirection(width() < 980
            ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    }
};


#endif // STUDENT_PORTAL_H
