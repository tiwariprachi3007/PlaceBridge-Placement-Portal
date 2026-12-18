#ifndef LOGIN_PAGE_H
#define LOGIN_PAGE_H

#include "theme.h"
#include "context.h"
#include "SecurityManager.h"
#include "dialogs.h"
#include "SystemServices.h"
#include <QJsonDocument>
#include <QHostAddress>
#include <QNetworkReply>
#include <QSet>
#include <QSettings>

// Custom-painted dark navy background with subtle emerald/cyan/turquoise ambient glows.
class LandingCanvas : public QWidget {
public:
    explicit LandingCanvas(QWidget *parent = nullptr) : QWidget(parent) {
        setAttribute(Qt::WA_StyledBackground, true);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(rect());

        QLinearGradient base(r.topLeft(), r.bottomRight());
        base.setColorAt(0.0, QColor("#070E1C"));
        base.setColorAt(0.5, QColor("#0B1426"));
        base.setColorAt(1.0, QColor("#081120"));
        p.fillRect(r, base);

        // Top-left emerald radial aura
        QRadialGradient leftGlow(QPointF(r.width() * 0.12, 110), qMax(340.0, r.width() * 0.42));
        leftGlow.setColorAt(0.0, QColor(16, 185, 129, 44));
        leftGlow.setColorAt(0.55, QColor(20, 184, 166, 16));
        leftGlow.setColorAt(1.0, QColor(11, 20, 38, 0));
        p.fillRect(r, leftGlow);

        // Top-right cyan/turquoise radial aura
        QRadialGradient rightGlow(QPointF(r.width() * 0.86, 180), qMax(320.0, r.width() * 0.38));
        rightGlow.setColorAt(0.0, QColor(45, 212, 191, 38));
        rightGlow.setColorAt(0.55, QColor(6, 182, 212, 14));
        rightGlow.setColorAt(1.0, QColor(11, 20, 38, 0));
        p.fillRect(r, rightGlow);

        // Lower-center subtle glow behind metrics & journey
        QRadialGradient lowGlow(QPointF(r.width() * 0.50, r.height() * 0.72), qMax(320.0, r.width() * 0.46));
        lowGlow.setColorAt(0.0, QColor(16, 185, 129, 24));
        lowGlow.setColorAt(1.0, QColor(11, 20, 38, 0));
        p.fillRect(r, lowGlow);

        // Subtle architectural grid lines in the upper hero zone
        p.setPen(QPen(QColor(255, 255, 255, 7), 1));
        const int step = 48;
        const int maxY = qMin(height(), 720);
        for (int x = step; x < width(); x += step) p.drawLine(x, 0, x, maxY);
        for (int y = step; y < maxY; y += step) p.drawLine(0, y, width(), y);
    }
};

// Gradient "P" brand mark matching the cyan-emerald SaaS identity.
class BrandMark : public QWidget {
    int sz;

public:
    explicit BrandMark(int size = 38, QWidget *parent = nullptr) : QWidget(parent), sz(size) {
        setFixedSize(size, size);
    }

    void setMarkSize(int size) {
        sz = size;
        setFixedSize(size, size);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(rect());
        QLinearGradient grad(r.topLeft(), r.bottomRight());
        grad.setColorAt(0.0, QColor("#10B981"));
        grad.setColorAt(0.55, QColor("#14B8A6"));
        grad.setColorAt(1.0, QColor("#2DD4BF"));
        p.setPen(QPen(QColor(255, 255, 255, 70), 1));
        p.setBrush(grad);
        const qreal radius = sz / 3.2;
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);

        QFont f(Theme::sans(), qMax(10, int(sz / 2.2)), QFont::ExtraBold);
        p.setFont(f);
        p.setPen(QColor("#041019"));
        p.drawText(r, Qt::AlignCenter, "P");
    }
};

// Curved cyan-emerald gradient underline beneath "Opportunity."
class HeroUnderline : public QWidget {
public:
    explicit HeroUnderline(QWidget *parent = nullptr) : QWidget(parent) {
        setFixedHeight(14);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal w = qMin<qreal>(width(), 240.0);
        QPainterPath path;
        path.moveTo(4, 10.5);
        path.cubicTo(w * 0.28, 2.0, w * 0.68, 2.0, w - 4, 9.5);

        QLinearGradient g(0, 0, w, 0);
        g.setColorAt(0.0, QColor("#10B981"));
        g.setColorAt(0.5, QColor("#2DD4BF"));
        g.setColorAt(1.0, QColor("#06B6D4"));

        // Soft glow pass
        p.setPen(QPen(QColor(45, 212, 191, 65), 6.0, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(path);
        // Crisp gradient stroke
        p.setPen(QPen(QBrush(g), 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(path);
    }
};

// Compact mini icon/trust/avatar strips painted sharply inside Qt widgets.
class MiniBadgeStrip : public QWidget {
public:
    enum Kind { TrustLogos, Avatars, Partners, DriveSegments };

private:
    Kind kind;

public:
    explicit MiniBadgeStrip(Kind k, QWidget *parent = nullptr) : QWidget(parent), kind(k) {
        setFixedHeight(kind == DriveSegments ? 14 : 28);
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        if (kind == TrustLogos) {
            const QColor colors[] = { QColor("#10B981"), QColor("#2DD4BF"), QColor("#38BDF8") };
            const QStringList glyphs = { "U", "G", "P" };
            for (int i = 0; i < 3; ++i) {
                const QRectF c(i * 18.0, 2.0, 24.0, 24.0);
                p.setPen(QPen(QColor("#0B1426"), 2));
                p.setBrush(QColor("#11213D"));
                p.drawEllipse(c);
                p.setPen(colors[i]);
                p.setFont(QFont(Theme::sans(), 8, QFont::Bold));
                p.drawText(c, Qt::AlignCenter, glyphs[i]);
            }
            return;
        }

        if (kind == Avatars) {
            const QColor fills[] = { QColor("#10B981"), QColor("#0EA5E9"), QColor("#2DD4BF"), QColor("#1E3354") };
            const QStringList init = { "RS", "AP", "NK", "+4k" };
            for (int i = 0; i < 4; ++i) {
                const QRectF c(i * 19.0, 2.0, 24.0, 24.0);
                p.setPen(QPen(QColor("#0B1426"), 2));
                p.setBrush(fills[i]);
                p.drawEllipse(c);
                p.setPen(i == 3 ? QColor("#CBD5E1") : QColor("#041019"));
                p.setFont(QFont(Theme::sans(), i == 3 ? 7 : 8, QFont::Bold));
                p.drawText(c, Qt::AlignCenter, init[i]);
            }
            // Mini progress bar to the right if room
            const qreal barX = 92.0;
            if (width() > barX + 40) {
                const QRectF track(barX, 11.0, width() - barX, 6.0);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(255, 255, 255, 24));
                p.drawRoundedRect(track, 3, 3);
                QLinearGradient g(track.topLeft(), track.topRight());
                g.setColorAt(0.0, QColor("#10B981"));
                g.setColorAt(1.0, QColor("#2DD4BF"));
                p.setBrush(g);
                p.drawRoundedRect(QRectF(track.left(), track.top(), track.width() * 0.82, track.height()), 3, 3);
            }
            return;
        }

        if (kind == Partners) {
            const QColor bg(255, 255, 255, 18);
            const QColor bd(255, 255, 255, 36);
            const QColor fg[] = { QColor("#60A5FA"), QColor("#34D399"), QColor("#FBBF24"), QColor("#2DD4BF") };
            const QStringList lbl = { "G", "M", "A", "T" };
            for (int i = 0; i < 4; ++i) {
                const QRectF box(i * 30.0, 2.0, 24.0, 24.0);
                p.setPen(QPen(bd, 1));
                p.setBrush(bg);
                p.drawRoundedRect(box, 6, 6);
                p.setPen(fg[i]);
                p.setFont(QFont(Theme::sans(), 9, QFont::Bold));
                p.drawText(box, Qt::AlignCenter, lbl[i]);
            }
            return;
        }

        // DriveSegments
        const QRectF track(0, 3, width(), 8);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 18));
        p.drawRoundedRect(track, 4, 4);
        const qreal w = track.width() - 9;
        if (w <= 20) return;
        const qreal segs[] = { 0.42, 0.28, 0.18, 0.12 };
        const QColor cols[] = { QColor("#10B981"), QColor("#2DD4BF"), QColor("#38BDF8"), QColor("#FB7185") };
        qreal x = 1.0;
        for (int i = 0; i < 4; ++i) {
            const qreal sw = w * segs[i];
            p.setBrush(cols[i]);
            p.drawRoundedRect(QRectF(x, 4, sw, 6), 3, 3);
            x += sw + 2.5;
        }
    }
};

// Role icon badge painted inside each ecosystem tile.
class EcosystemIconBadge : public QWidget {
    QColor accent;
    QString symbol;

public:
    EcosystemIconBadge(const QColor &c, const QString &sym, QWidget *parent = nullptr)
        : QWidget(parent), accent(c), symbol(sym) {
        setFixedSize(40, 40);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(rect());
        QColor fill = accent;
        fill.setAlpha(38);
        QColor border = accent;
        border.setAlpha(110);
        p.setPen(QPen(border, 1.2));
        p.setBrush(fill);
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);

        p.setPen(accent.lighter(125));
        p.setFont(QFont(Theme::sans(), 12, QFont::Bold));
        p.drawText(r, Qt::AlignCenter, symbol);
    }
};

// Clickable glass ecosystem card for Students / Recruiters / Campus Teams.
class EcosystemTile : public QFrame {
    Q_OBJECT

public:
    EcosystemTile(const QString &num, const QString &title, const QString &sub,
                  const QColor &accent, const QString &glyph, QWidget *parent = nullptr)
        : QFrame(parent) {
        setObjectName("ecosystemNode");
        setAttribute(Qt::WA_StyledBackground, true);
        setCursor(Qt::PointingHandCursor);

        auto *row = new QHBoxLayout(this);
        row->setContentsMargins(14, 12, 14, 12);
        row->setSpacing(12);
        row->addWidget(new EcosystemIconBadge(accent, glyph));

        auto *textCol = new QVBoxLayout;
        textCol->setSpacing(2);
        auto *topLine = new QHBoxLayout;
        topLine->setSpacing(8);
        auto *numLbl = new QLabel(num);
        numLbl->setObjectName("ecosystemNodeNumber");
        auto *nameLbl = new QLabel(title);
        nameLbl->setObjectName("ecosystemNodeName");
        nameLbl->setWordWrap(true);
        topLine->addWidget(numLbl);
        topLine->addWidget(nameLbl, 1);

        auto *subLbl = new QLabel(sub);
        subLbl->setObjectName("ecosystemNodeSub");
        subLbl->setWordWrap(true);
        textCol->addLayout(topLine);
        textCol->addWidget(subLbl);
        row->addLayout(textCol, 1);

        auto *arrow = new QLabel("→");
        arrow->setObjectName("ecosystemNodeNumber");
        row->addWidget(arrow);
    }

signals:
    void activated();

protected:
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && rect().contains(e->pos())) emit activated();
        QFrame::mouseReleaseEvent(e);
    }
};

// Glowing curved wave connecting the 3 placement journey stages.
class JourneyWaveCanvas : public QWidget {
public:
    explicit JourneyWaveCanvas(QWidget *parent = nullptr) : QWidget(parent) {
        setFixedHeight(78);
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal pad = qMin<qreal>(44.0, width() * 0.14);
        const qreal left = pad;
        const qreal right = qMax(left + 40.0, width() - pad);
        const qreal mid = (left + right) / 2.0;

        const QPointF p1(left, 48);
        const QPointF p2(mid, 34);
        const QPointF p3(right, 22);

        QPainterPath wave;
        wave.moveTo(p1);
        wave.cubicTo(QPointF(left + (mid - left) * 0.42, 10),
                     QPointF(left + (mid - left) * 0.62, 62), p2);
        wave.cubicTo(QPointF(mid + (right - mid) * 0.38, 6),
                     QPointF(mid + (right - mid) * 0.68, 56), p3);

        QLinearGradient grad(p1, p3);
        grad.setColorAt(0.0, QColor("#10B981"));
        grad.setColorAt(0.5, QColor("#2DD4BF"));
        grad.setColorAt(1.0, QColor("#06B6D4"));

        // Soft glowing aura along curve
        p.setPen(QPen(QColor(45, 212, 191, 52), 7.5, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(wave);

        p.setPen(QPen(QBrush(grad), 2.8, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(wave);

        const QPointF pts[] = { p1, p2, p3 };
        const QColor nodeColors[] = { QColor("#10B981"), QColor("#2DD4BF"), QColor("#06B6D4") };
        for (int i = 0; i < 3; ++i) {
            // Outer halo
            p.setPen(Qt::NoPen);
            QColor halo = nodeColors[i];
            halo.setAlpha(48);
            p.setBrush(halo);
            p.drawEllipse(pts[i], 19, 19);

            // Node circle
            p.setPen(QPen(nodeColors[i], 2.2));
            p.setBrush(i == 2 ? nodeColors[i] : QColor("#0B1426"));
            p.drawEllipse(pts[i], 12, 12);

            p.setPen(i == 2 ? QColor("#041019") : QColor("#F8FAFC"));
            p.setFont(QFont(Theme::sans(), 8, QFont::ExtraBold));
            p.drawText(QRectF(pts[i].x() - 12, pts[i].y() - 12, 24, 24),
                       Qt::AlignCenter, QString::number(i + 1));
        }
    }
};

class PlacementJourney : public QWidget {
public:
    explicit PlacementJourney(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumWidth(0);
        setAccessibleName("PlaceBridge placement journey");
        setAccessibleDescription("Discover drives and roles, apply and screen with automated shortlists, and get placed.");

        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(10);
        layout->addWidget(new JourneyWaveCanvas);

        auto *stages = new Theme::ResponsiveGrid(155, 10);
        auto makeStage = [&](const QString &num, const QString &title, const QString &sub, bool highlight) {
            auto *card = new QFrame;
            card->setObjectName("journeyStageCard");
            card->setAttribute(Qt::WA_StyledBackground, true);
            auto *v = new QVBoxLayout(card);
            v->setContentsMargins(12, 10, 12, 10);
            v->setSpacing(3);
            auto *head = new QHBoxLayout;
            head->setSpacing(6);
            auto *badge = new QLabel(num);
            badge->setObjectName("ecosystemNodeNumber");
            auto *t = new QLabel(title);
            t->setObjectName("journeyStageTitle");
            t->setWordWrap(true);
            head->addWidget(badge);
            head->addWidget(t, 1);
            auto *s = new QLabel(sub);
            s->setObjectName("journeyStageSub");
            s->setWordWrap(true);
            if (highlight) t->setStyleSheet("color:#5EEAD4;");
            v->addLayout(head);
            v->addWidget(s);
            return card;
        };
        stages->addWidget(makeStage("01.", "Discover", "Browse Drives & Roles", false));
        stages->addWidget(makeStage("02.", "Apply & Screen", "Automated Shortlists", false));
        stages->addWidget(makeStage("03.", "Get Placed!", "Offer & Celebration", true));
        layout->addWidget(stages);
    }
};

class ShowcaseFrame : public QFrame {
public:
    explicit ShowcaseFrame(QWidget *parent = nullptr) : QFrame(parent) {
        setObjectName("showcase");
        setAttribute(Qt::WA_StyledBackground, true);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(rect());
        QLinearGradient grad(r.topLeft(), r.bottomRight());
        grad.setColorAt(0.0, QColor("#070D16"));
        grad.setColorAt(0.55, QColor("#0B1629"));
        grad.setColorAt(1.0, QColor("#070D16"));
        p.fillRect(rect(), grad);

        QRadialGradient glow1(QPointF(r.width() * 0.22, r.height() * 0.22), qMax(260.0, r.width() * 0.65));
        glow1.setColorAt(0.0, QColor(16, 185, 129, 46));
        glow1.setColorAt(0.55, QColor(45, 212, 191, 16));
        glow1.setColorAt(1.0, QColor(7, 13, 22, 0));
        p.fillRect(rect(), glow1);

        QRadialGradient glow2(QPointF(r.width() * 0.78, r.height() * 0.78), qMax(220.0, r.width() * 0.55));
        glow2.setColorAt(0.0, QColor(45, 212, 191, 30));
        glow2.setColorAt(1.0, QColor(7, 13, 22, 0));
        p.fillRect(rect(), glow2);

        p.setPen(QPen(QColor(255, 255, 255, 28), 1));
        p.drawLine(width() - 1, 0, width() - 1, height());
    }
};

// Split-screen sign-in: midnight navy showcase panel on the left, frosted dark-glass auth card on the right.
// Passwords are verified against salted hashes in the SQLite-backed DataStore.
class LoginPage : public QWidget {
    Q_OBJECT

    DataStore *store;
    QString role = "Student";
    bool createMode = false;

    QLabel *title, *sub, *hint;
    QLabel *error;
    QWidget *nameBox, *extraBox;
    QLabel *extraLabel;
    QLineEdit *nameEdit, *extraEdit, *emailEdit, *pwEdit;
    QPushButton *submitBtn, *toggleBtn, *showPw, *forgotBtn;
    QCheckBox *remember;
    QTimer *lockoutTimer = nullptr;
    RestClient *restClient = nullptr;
    int lockoutSeconds = 0;
    QString lockedEmail;
    QStackedWidget *viewStack = nullptr;
    QWidget *landingView = nullptr;
    QWidget *landingContent = nullptr;
    QWidget *authView = nullptr;
    QWidget *authRow = nullptr;
    QWidget *compactBrand = nullptr;
    QScrollArea *landingScroll = nullptr;
    QHBoxLayout *landingHeaderLayout = nullptr;
    QHBoxLayout *landingBrandLayout = nullptr;
    QVBoxLayout *landingContentLayout = nullptr;
    QPushButton *landingLoginButton = nullptr;
    QPushButton *landingStartButton = nullptr;
    QPushButton *homeButton = nullptr;
    QWidget *landingNavWidget = nullptr;
    BrandMark *landingLogo = nullptr;
    QLabel *landingBrandTagline = nullptr;
    QLabel *landingEyebrow = nullptr;
    QWidget *statsSection = nullptr;
    QWidget *journeySection = nullptr;
    QWidget *benefitsSection = nullptr;
    QHBoxLayout *rootLayout = nullptr;
    QVBoxLayout *formOuterLayout = nullptr;
    QVBoxLayout *cardLayout = nullptr;
    QWidget *showcasePanel = nullptr;
    QFrame *demoStrip = nullptr;
    QMap<QString, QPushButton *> roleButtons;

public:
    explicit LoginPage(DataStore *s, QWidget *parent = nullptr) : QWidget(parent), store(s) {
        setObjectName("canvas");
        setAttribute(Qt::WA_StyledBackground, true);
        auto *pageLayout = new QVBoxLayout(this);
        pageLayout->setContentsMargins(0, 0, 0, 0);
        pageLayout->setSpacing(0);
        pageLayout->setSizeConstraint(QLayout::SetNoConstraint);
        viewStack = new QStackedWidget(this);
        viewStack->setObjectName("welcomeStack");
        viewStack->setMinimumSize(0, 0);
        pageLayout->addWidget(viewStack);

        landingView = buildLanding();
        viewStack->addWidget(landingView);

        authView = new QWidget;
        authView->setObjectName("authView");
        auto *authLayout = new QVBoxLayout(authView);
        authLayout->setContentsMargins(0, 0, 0, 0);
        authLayout->setSpacing(0);
        authLayout->setSizeConstraint(QLayout::SetNoConstraint);
        compactBrand = buildCompactBrand();
        authLayout->addWidget(compactBrand);
        authRow = new QWidget;
        authRow->setMinimumWidth(0);
        rootLayout = new QHBoxLayout(authRow);
        rootLayout->setContentsMargins(0, 0, 0, 0);
        rootLayout->setSpacing(0);
        rootLayout->setSizeConstraint(QLayout::SetNoConstraint);
        showcasePanel = buildShowcase();
        showcasePanel->setMinimumWidth(0);
        showcasePanel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        rootLayout->addWidget(showcasePanel, 1);
        rootLayout->addWidget(buildForm(), 1);
        authLayout->addWidget(authRow, 1);
        viewStack->addWidget(authView);
        viewStack->setCurrentWidget(landingView);

        applyRole("Student");
        applyMode();
        emailEdit->setText(QSettings().value("lastEmail").toString());
        remember->setChecked(!emailEdit->text().isEmpty());
        lockoutTimer = new QTimer(this);
        lockoutTimer->setInterval(1000);
        connect(lockoutTimer, &QTimer::timeout, this, [this]() {
            if (--lockoutSeconds <= 0) {
                lockoutTimer->stop();
                submitBtn->setEnabled(true);
                error->setText("You can try signing in again.");
            } else {
                error->setText(QString("Too many failed attempts. Try again in %1 seconds.")
                                   .arg(lockoutSeconds));
            }
        });
    }

    void reset() {
        if (restClient) {
            restClient->logout();
            restClient->deleteLater();
            restClient = nullptr;
        }
        if (lockoutTimer) lockoutTimer->stop();
        lockoutSeconds = 0;
        if (submitBtn) submitBtn->setEnabled(true);
        pwEdit->clear();
        error->hide();
        createMode = false;
        applyMode();
        if (viewStack && landingView) viewStack->setCurrentWidget(landingView);
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        const bool compact = width() < 900;
        if (showcasePanel) showcasePanel->setVisible(!compact);
        if (compactBrand) compactBrand->setVisible(compact);
        if (rootLayout) {
            rootLayout->setStretch(0, compact ? 0 : 1);
            rootLayout->setStretch(1, 1);
        }
        if (formOuterLayout)
            formOuterLayout->setContentsMargins(compact ? 14 : 36, compact ? 14 : 28,
                                                 compact ? 14 : 36, compact ? 14 : 28);
        if (cardLayout)
            cardLayout->setContentsMargins(compact ? 20 : 32, compact ? 20 : 28,
                                           compact ? 20 : 32, compact ? 20 : 28);
        if (landingContent) {
            landingContent->setProperty("compact", width() < 640);
            landingContent->style()->unpolish(landingContent);
            landingContent->style()->polish(landingContent);
        }
        if (landingHeaderLayout)
            landingHeaderLayout->setContentsMargins(width() < 420 ? 10 : 24, 12,
                                                     width() < 420 ? 10 : 24, 12);
        if (landingHeaderLayout) landingHeaderLayout->setSpacing(width() < 420 ? 6 : 10);
        if (landingBrandLayout) landingBrandLayout->setSpacing(width() < 420 ? 6 : 10);
        if (landingContentLayout)
            landingContentLayout->setContentsMargins(width() < 420 ? 12 : 28, 0,
                                                      width() < 420 ? 12 : 28, 32);
        if (landingNavWidget) landingNavWidget->setVisible(width() >= 960);
        if (landingLogo) landingLogo->setMarkSize(width() < 420 ? 30 : 38);
        if (landingBrandTagline) landingBrandTagline->setVisible(width() >= 480);
        if (landingLoginButton) landingLoginButton->setText(width() < 420 ? "Login" : "Log in");
        if (landingStartButton) landingStartButton->setText(width() < 420 ? "Get Started" : "Get Started →");
        if (landingEyebrow)
            landingEyebrow->setText(width() < 420 ? "⚡ NEXT-GEN PLACEMENT PLATFORM"
                                                  : "⚡  THE NEXT-GEN CAMPUS PLACEMENT PLATFORM");
    }

signals:
    void authenticated(const QString &email);

private:
    QWidget *buildLanding() {
        landingScroll = new QScrollArea;
        landingScroll->setObjectName("landingScroll");
        landingScroll->setFrameShape(QFrame::NoFrame);
        landingScroll->setWidgetResizable(true);
        landingScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        landingScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

        landingContent = new LandingCanvas;
        landingContent->setObjectName("landingPage");
        landingContentLayout = new QVBoxLayout(landingContent);
        auto *contentLayout = landingContentLayout;
        contentLayout->setContentsMargins(28, 0, 28, 32);
        contentLayout->setSpacing(34);

        // 1. Top Navigation Bar
        auto *header = new QWidget;
        header->setObjectName("landingHeader");
        header->setAttribute(Qt::WA_StyledBackground, true);
        landingHeaderLayout = new QHBoxLayout(header);
        landingHeaderLayout->setContentsMargins(24, 12, 24, 12);
        landingHeaderLayout->setSpacing(10);

        landingBrandLayout = new QHBoxLayout;
        auto *brand = landingBrandLayout;
        brand->setSpacing(10);
        landingLogo = new BrandMark(38);
        brand->addWidget(landingLogo);
        auto *brandText = new QVBoxLayout;
        brandText->setSpacing(1);
        auto *brandName = new QLabel("PlaceBridge");
        brandName->setObjectName("landingBrand");
        landingBrandTagline = new QLabel("CAMPUS CAREERS, CONNECTED");
        landingBrandTagline->setObjectName("landingTagline");
        brandText->addWidget(brandName);
        brandText->addWidget(landingBrandTagline);
        brand->addLayout(brandText);
        landingHeaderLayout->addLayout(brand);
        landingHeaderLayout->addStretch(1);

        auto *nav = new QFrame;
        landingNavWidget = nav;
        nav->setObjectName("landingNav");
        nav->setAttribute(Qt::WA_StyledBackground, true);
        auto *navPill = new QFrame;
        navPill->setObjectName("landingNavPill");
        navPill->setAttribute(Qt::WA_StyledBackground, true);
        auto *navOuter = new QHBoxLayout(nav);
        navOuter->setContentsMargins(0, 0, 0, 0);
        navOuter->addWidget(navPill);
        auto *navLayout = new QHBoxLayout(navPill);
        navLayout->setContentsMargins(6, 4, 6, 4);
        navLayout->setSpacing(2);

        auto makeNavLink = [navPill](const QString &text, bool active = false) {
            auto *button = new QPushButton(text, navPill);
            button->setObjectName("landingNavLink");
            button->setProperty("active", active);
            button->setCursor(Qt::PointingHandCursor);
            button->setMinimumHeight(32);
            return button;
        };
        auto *opportunitiesLink = makeNavLink("●  Opportunities", true);
        auto *journeyLink = makeNavLink("How It Works");
        auto *teamsLink = makeNavLink("For Campus Teams");
        auto *storiesLink = makeNavLink("Success Stories");
        auto *resourcesLink = makeNavLink("Resources");
        navLayout->addWidget(opportunitiesLink);
        navLayout->addWidget(journeyLink);
        navLayout->addWidget(teamsLink);
        navLayout->addWidget(storiesLink);
        navLayout->addWidget(resourcesLink);
        landingHeaderLayout->addWidget(nav);
        landingHeaderLayout->addStretch(1);

        auto setNavActive = [opportunitiesLink, journeyLink, teamsLink, storiesLink, resourcesLink](QPushButton *target) {
            for (QPushButton *b : { opportunitiesLink, journeyLink, teamsLink, storiesLink, resourcesLink }) {
                b->setProperty("active", b == target);
                b->style()->unpolish(b);
                b->style()->polish(b);
            }
        };
        connect(opportunitiesLink, &QPushButton::clicked, this, [this, setNavActive, opportunitiesLink]() {
            setNavActive(opportunitiesLink);
            if (landingScroll && statsSection) landingScroll->ensureWidgetVisible(statsSection, 0, 18);
        });
        connect(journeyLink, &QPushButton::clicked, this, [this, setNavActive, journeyLink]() {
            setNavActive(journeyLink);
            if (landingScroll && journeySection) landingScroll->ensureWidgetVisible(journeySection, 0, 18);
        });
        connect(teamsLink, &QPushButton::clicked, this, [this, setNavActive, teamsLink]() {
            setNavActive(teamsLink);
            if (landingScroll && benefitsSection) landingScroll->ensureWidgetVisible(benefitsSection, 0, 18);
        });
        connect(storiesLink, &QPushButton::clicked, this, [this, setNavActive, storiesLink]() {
            setNavActive(storiesLink);
            if (landingScroll && statsSection) landingScroll->ensureWidgetVisible(statsSection, 0, 18);
        });
        connect(resourcesLink, &QPushButton::clicked, this, [this, setNavActive, resourcesLink]() {
            setNavActive(resourcesLink);
            if (landingScroll && benefitsSection) landingScroll->ensureWidgetVisible(benefitsSection, 0, 18);
        });

        landingLoginButton = new QPushButton("Log in");
        landingLoginButton->setObjectName("landingLogin");
        landingLoginButton->setCursor(Qt::PointingHandCursor);
        landingLoginButton->setMinimumHeight(40);
        landingStartButton = new QPushButton("Get Started →");
        landingStartButton->setObjectName("landingGetStarted");
        landingStartButton->setCursor(Qt::PointingHandCursor);
        landingStartButton->setMinimumHeight(40);
        landingHeaderLayout->addWidget(landingLoginButton);
        landingHeaderLayout->addWidget(landingStartButton);
        connect(landingLoginButton, &QPushButton::clicked, this, [this]() { openAuthentication(false); });
        connect(landingStartButton, &QPushButton::clicked, this, [this]() { openAuthentication(true); });
        contentLayout->addWidget(header);

        // 2. Hero Section (2-column)
        auto *hero = new QWidget;
        hero->setObjectName("landingHero");
        auto *heroLayout = new QVBoxLayout(hero);
        heroLayout->setContentsMargins(0, 14, 0, 4);
        auto *heroColumns = new Theme::ResponsiveGrid(390, 34);
        heroColumns->setObjectName("landingHeroColumns");

        // Left Hero Column
        auto *copy = new QWidget;
        auto *copyLayout = new QVBoxLayout(copy);
        copyLayout->setContentsMargins(0, 6, 0, 6);
        copyLayout->setSpacing(16);

        landingEyebrow = new QLabel("⚡  THE NEXT-GEN CAMPUS PLACEMENT PLATFORM");
        landingEyebrow->setObjectName("landingEyebrow");
        landingEyebrow->setWordWrap(true);
        copyLayout->addWidget(landingEyebrow, 0, Qt::AlignLeft);

        auto *headlineWrap = new QVBoxLayout;
        headlineWrap->setSpacing(2);
        auto *headline = new QLabel;
        headline->setObjectName("landingHeroTitle");
        headline->setTextFormat(Qt::RichText);
        headline->setWordWrap(true);
        headline->setText(
            QString("<span style=\"font-family:'%1', Georgia, serif; color:#F8FAFC;\">Where Talent Meets</span><br/>"
                    "<span style=\"font-family:'%1', Georgia, serif; color:#2DD4BF;\">Opportunity.</span>")
                .arg(Theme::serif()));
        headlineWrap->addWidget(headline);
        headlineWrap->addWidget(new HeroUnderline);
        copyLayout->addLayout(headlineWrap);

        auto *description = new QLabel(
            "A smarter, connected ecosystem for students, recruiters, and placement teams to discover, match, and launch successful careers.");
        description->setObjectName("landingHeroText");
        description->setWordWrap(true);
        description->setMaximumWidth(560);
        copyLayout->addWidget(description);

        auto *heroActions = new Theme::ResponsiveGrid(175, 12);
        auto *heroLogin = new QPushButton("Login to Your Portal →");
        heroLogin->setObjectName("landingPrimary");
        heroLogin->setMinimumHeight(48);
        auto *heroExplore = new QPushButton("Explore Opportunities");
        heroExplore->setObjectName("landingSecondary");
        heroExplore->setMinimumHeight(48);
        heroLogin->setCursor(Qt::PointingHandCursor);
        heroExplore->setCursor(Qt::PointingHandCursor);
        heroActions->addWidget(heroLogin);
        heroActions->addWidget(heroExplore);
        copyLayout->addWidget(heroActions);
        connect(heroLogin, &QPushButton::clicked, this, [this]() { openAuthentication(false); });
        connect(heroExplore, &QPushButton::clicked, this, [this]() {
            if (landingScroll && statsSection) landingScroll->ensureWidgetVisible(statsSection, 0, 18);
        });

        auto *trustRow = new QHBoxLayout;
        trustRow->setSpacing(10);
        auto *trustLogos = new MiniBadgeStrip(MiniBadgeStrip::TrustLogos);
        trustLogos->setFixedWidth(64);
        auto *trustLine = new QLabel("Trusted by 500+ top universities & global employers");
        trustLine->setObjectName("landingTrustLine");
        trustLine->setWordWrap(true);
        trustRow->addWidget(trustLogos);
        trustRow->addWidget(trustLine, 1);
        copyLayout->addLayout(trustRow);
        copyLayout->addStretch(1);
        heroColumns->addWidget(copy);

        // Right Hero Column: One Connected Ecosystem Glass Panel
        auto *ecosystem = new QFrame;
        ecosystem->setObjectName("landingEcosystem");
        ecosystem->setAttribute(Qt::WA_StyledBackground, true);
        auto *ecosystemLayout = new QVBoxLayout(ecosystem);
        ecosystemLayout->setContentsMargins(22, 22, 22, 22);
        ecosystemLayout->setSpacing(14);

        auto *ecosystemHeader = new QHBoxLayout;
        ecosystemHeader->setSpacing(8);
        auto *ecosystemTitle = new QLabel("One Connected Ecosystem");
        ecosystemTitle->setObjectName("ecosystemTitle");
        ecosystemTitle->setWordWrap(true);
        auto *ecosystemStatus = new QLabel("PLACEBRIDGE WORKSPACE");
        ecosystemStatus->setObjectName("ecosystemBadge");
        ecosystemHeader->addWidget(ecosystemTitle, 1);
        ecosystemHeader->addWidget(ecosystemStatus);
        ecosystemLayout->addLayout(ecosystemHeader);

        auto *studentTile = new EcosystemTile("01", "Students", "Find your dream role.",
                                              QColor("#10B981"), "S");
        auto *recruiterTile = new EcosystemTile("02", "Recruiters", "Discover top talent.",
                                                QColor("#2DD4BF"), "R");
        auto *campusTile = new EcosystemTile("03", "Campus Teams", "Manage placement drives.",
                                             QColor("#38BDF8"), "C");
        connect(studentTile, &EcosystemTile::activated, this, [this]() { openAuthenticationForRole("Student"); });
        connect(recruiterTile, &EcosystemTile::activated, this, [this]() { openAuthenticationForRole("Recruiter"); });
        connect(campusTile, &EcosystemTile::activated, this, [this]() { openAuthenticationForRole("Admin"); });
        ecosystemLayout->addWidget(studentTile);
        ecosystemLayout->addWidget(recruiterTile);
        ecosystemLayout->addWidget(campusTile);

        auto *pulseBar = new QFrame;
        pulseBar->setObjectName("ecosystemPulseBar");
        pulseBar->setAttribute(Qt::WA_StyledBackground, true);
        pulseBar->setCursor(Qt::PointingHandCursor);
        auto *pulseLayout = new QHBoxLayout(pulseBar);
        pulseLayout->setContentsMargins(14, 11, 14, 11);
        pulseLayout->setSpacing(10);
        auto *pulseDot = new QLabel("●");
        pulseDot->setStyleSheet("color:#10B981; font-size:11px;");
        auto *liveLabel = new QLabel("1,420+ Active Opportunities Listed");
        liveLabel->setObjectName("ecosystemFootLabel");
        liveLabel->setWordWrap(true);
        auto *pulseArrow = new QLabel("→");
        pulseArrow->setObjectName("ecosystemFootValue");
        pulseLayout->addWidget(pulseDot);
        pulseLayout->addWidget(liveLabel, 1);
        pulseLayout->addWidget(pulseArrow);
        ecosystemLayout->addWidget(pulseBar);
        heroColumns->addWidget(ecosystem);

        heroLayout->addWidget(heroColumns);
        contentLayout->addWidget(hero);

        // 3. Statistics Section
        statsSection = new QWidget;
        statsSection->setObjectName("landingStats");
        auto *statsLayout = new QVBoxLayout(statsSection);
        statsLayout->setContentsMargins(0, 6, 0, 0);
        statsLayout->setSpacing(14);
        auto *statsHeading = new QLabel("Real opportunities. A clearer picture.");
        statsHeading->setObjectName("landingSectionTitle");
        statsHeading->setWordWrap(true);
        auto *statsCaption = new QLabel("Sample campus placement activity across registered students, hiring partners, and active drives.");
        statsCaption->setObjectName("landingSectionText");
        statsCaption->setWordWrap(true);
        statsLayout->addWidget(statsHeading);
        statsLayout->addWidget(statsCaption);

        auto *metrics = new Theme::ResponsiveGrid(220, 16);
        metrics->addWidget(landingMetric(
            "4,820", "Students", "Students Registered",
            "+18% this month", "emerald",
            new MiniBadgeStrip(MiniBadgeStrip::Avatars),
            "Verified candidate profiles ready for drives"));
        metrics->addWidget(landingMetric(
            "186", "Hiring Partners", "Hiring Partners",
            "+24 new", "teal",
            new MiniBadgeStrip(MiniBadgeStrip::Partners),
            "Global employers & Dream tier recruiters"));
        metrics->addWidget(landingMetric(
            "642", "Placement Opportunities", "Placement Drives",
            "● Live Now  |  Active", "live",
            new MiniBadgeStrip(MiniBadgeStrip::DriveSegments),
            "Open & upcoming multi-round campus drives"));
        statsLayout->addWidget(metrics);
        contentLayout->addWidget(statsSection);

        // 4. Placement Journey
        journeySection = new QFrame;
        journeySection->setObjectName("landingJourneyPanel");
        journeySection->setAttribute(Qt::WA_StyledBackground, true);
        auto *journeyLayout = new QVBoxLayout(journeySection);
        journeyLayout->setContentsMargins(24, 22, 24, 22);
        journeyLayout->setSpacing(14);
        auto *journeyHeader = new QHBoxLayout;
        journeyHeader->setSpacing(10);
        auto *journeyTitle = new QLabel("A Journey with a Clear Next Step");
        journeyTitle->setObjectName("landingJourneyTitle");
        journeyTitle->setWordWrap(true);
        auto *journeyBadge = new QLabel("3-STAGE PIPELINE");
        journeyBadge->setObjectName("ecosystemBadge");
        journeyHeader->addWidget(journeyTitle, 1);
        journeyHeader->addWidget(journeyBadge);
        auto *journeyText = new QLabel("Discover drives and roles, pass automated shortlists, and celebrate your placement offer.");
        journeyText->setObjectName("landingJourneyText");
        journeyText->setWordWrap(true);
        journeyLayout->addLayout(journeyHeader);
        journeyLayout->addWidget(journeyText);
        journeyLayout->addWidget(new PlacementJourney);
        contentLayout->addWidget(journeySection);

        // 5. Role Benefits / Campus Teams Section
        benefitsSection = new QWidget;
        benefitsSection->setObjectName("landingBenefits");
        auto *benefitsLayout = new QVBoxLayout(benefitsSection);
        benefitsLayout->setContentsMargins(0, 4, 0, 0);
        benefitsLayout->setSpacing(16);
        auto *benefitsTitle = new QLabel("Designed around the people behind every placement");
        benefitsTitle->setObjectName("landingSectionTitle");
        benefitsTitle->setWordWrap(true);
        auto *benefitCards = new Theme::ResponsiveGrid(240, 16);
        benefitCards->addWidget(landingBenefit("For Students", "Explore eligible drives, build ATS-ready resumes in Resume Studio, and track offers in real time.", "#10B981"));
        benefitCards->addWidget(landingBenefit("For Recruiters", "Screen qualified talent, score multi-round interviews, and publish shortlists effortlessly.", "#2DD4BF"));
        benefitCards->addWidget(landingBenefit("For Campus Teams", "Coordinate student records, conflict-free calendars, and institutional analytics in one portal.", "#38BDF8"));
        benefitsLayout->addWidget(benefitsTitle);
        benefitsLayout->addWidget(benefitCards);
        contentLayout->addWidget(benefitsSection);

        auto *footer = new QWidget;
        footer->setObjectName("landingFooter");
        auto *footerLayout = new QHBoxLayout(footer);
        footerLayout->setContentsMargins(0, 18, 0, 0);
        footerLayout->setSpacing(12);
        auto *footerText = new QLabel("PlaceBridge  ·  Campus Careers, Connected");
        footerText->setObjectName("landingFooterText");
        footerText->setWordWrap(true);
        auto *footerLogin = new QPushButton("Log in");
        footerLogin->setObjectName("landingNavLink");
        footerLogin->setCursor(Qt::PointingHandCursor);
        footerLayout->addWidget(footerText, 1);
        footerLayout->addWidget(footerLogin);
        connect(footerLogin, &QPushButton::clicked, this, [this]() { openAuthentication(false); });
        contentLayout->addWidget(footer);

        landingScroll->setWidget(landingContent);
        return landingScroll;
    }

    QFrame *landingMetric(const QString &value, const QString &objectKey, const QString &title,
                          const QString &badgeText, const QString &badgeTone,
                          QWidget *visualWidget, const QString &detail) {
        auto *frame = new QFrame;
        frame->setObjectName("landingMetric_" + objectKey.toLower().replace(' ', '_'));
        frame->setProperty("landingCard", "metric");
        frame->setAttribute(Qt::WA_StyledBackground, true);
        auto *layout = new QVBoxLayout(frame);
        layout->setContentsMargins(20, 18, 20, 18);
        layout->setSpacing(10);

        auto *topRow = new QHBoxLayout;
        topRow->setSpacing(8);
        auto *name = new QLabel(title);
        name->setObjectName("landingMetricTitle");
        name->setWordWrap(true);
        auto *badge = new QLabel(badgeText);
        badge->setProperty("metricBadge", badgeTone);
        badge->setAlignment(Qt::AlignCenter);
        topRow->addWidget(name, 1);
        topRow->addWidget(badge);
        layout->addLayout(topRow);

        auto *number = new QLabel(value);
        number->setObjectName("landingMetricValue");
        layout->addWidget(number);

        if (visualWidget) layout->addWidget(visualWidget);

        auto *description = new QLabel(detail);
        description->setObjectName("landingMetricText");
        description->setWordWrap(true);
        layout->addWidget(description);
        return frame;
    }

    QFrame *landingBenefit(const QString &title, const QString &description, const QString &accentHex) {
        auto *frame = new QFrame;
        frame->setObjectName("landingBenefitCard");
        frame->setAttribute(Qt::WA_StyledBackground, true);
        auto *layout = new QVBoxLayout(frame);
        layout->setContentsMargins(20, 18, 20, 18);
        layout->setSpacing(8);
        auto *accentBar = new QFrame;
        accentBar->setFixedSize(36, 3);
        accentBar->setStyleSheet(QString("background:%1; border-radius:2px;").arg(accentHex));
        auto *name = new QLabel(title);
        name->setObjectName("landingBenefitTitle");
        auto *text = new QLabel(description);
        text->setObjectName("landingBenefitText");
        text->setWordWrap(true);
        layout->addWidget(accentBar);
        layout->addWidget(name);
        layout->addWidget(text);
        return frame;
    }

    QWidget *buildCompactBrand() {
        auto *bar = new QWidget;
        bar->setObjectName("compactBrandBar");
        bar->setAttribute(Qt::WA_StyledBackground, true);
        auto *layout = new QHBoxLayout(bar);
        layout->setContentsMargins(18, 12, 18, 10);
        layout->setSpacing(10);
        layout->addWidget(new BrandMark(34));
        auto *copy = new QVBoxLayout;
        copy->setSpacing(1);
        auto *name = new QLabel("PlaceBridge");
        name->setObjectName("compactBrandName");
        auto *tagline = new QLabel("Where Talent Meets Opportunity");
        tagline->setObjectName("compactBrandTagline");
        copy->addWidget(name);
        copy->addWidget(tagline);
        layout->addLayout(copy, 1);
        return bar;
    }

    void openAuthentication(bool registerAccount) {
        if (!viewStack || !authView) return;
        createMode = registerAccount;
        error->hide();
        applyMode();
        viewStack->setCurrentWidget(authView);
        if (registerAccount) nameEdit->setFocus();
        else emailEdit->setFocus();
    }

    void openAuthenticationForRole(const QString &targetRole) {
        applyRole(targetRole);
        openAuthentication(false);
    }

    QWidget *buildShowcase() {
        auto *f = new ShowcaseFrame;
        auto *v = new QVBoxLayout(f);
        v->setContentsMargins(46, 36, 46, 36);
        v->setSpacing(16);

        auto *brand = new QHBoxLayout;
        brand->setSpacing(11);
        brand->addWidget(new BrandMark(40));
        auto *bn = new QLabel("PlaceBridge");
        bn->setObjectName("showBrand");
        brand->addWidget(bn);
        brand->addStretch();
        v->addLayout(brand);

        auto *pill = new QLabel("⚡  THE NEXT-GEN CAMPUS PLACEMENT PLATFORM");
        pill->setObjectName("showPill");
        pill->setWordWrap(true);
        v->addWidget(pill, 0, Qt::AlignLeft);

        auto *titleGroup = new QVBoxLayout;
        titleGroup->setSpacing(2);
        auto *headline = new QLabel;
        headline->setObjectName("showTitle");
        headline->setTextFormat(Qt::RichText);
        headline->setWordWrap(true);
        headline->setText(
            QString("<span style=\"font-family:'%1', Georgia, serif; color:#F8FAFC;\">Welcome to</span><br/>"
                    "<span style=\"font-family:'%1', Georgia, serif; color:#2DD4BF;\">PlaceBridge.</span>")
                .arg(Theme::serif()));
        titleGroup->addWidget(headline);
        titleGroup->addWidget(new HeroUnderline);
        v->addLayout(titleGroup);

        auto *s = new QLabel("Where Talent Meets Opportunity. Connect students, recruiters, and placement teams "
                             "in one intelligent workspace.");
        s->setObjectName("showSub");
        s->setWordWrap(true);
        s->setMaximumWidth(540);
        v->addWidget(s);

        auto *journeyCard = new QFrame;
        journeyCard->setObjectName("landingJourneyPanel");
        journeyCard->setAttribute(Qt::WA_StyledBackground, true);
        auto *jcLayout = new QVBoxLayout(journeyCard);
        jcLayout->setContentsMargins(16, 14, 16, 14);
        jcLayout->setSpacing(8);
        jcLayout->addWidget(new PlacementJourney);
        v->addWidget(journeyCard);

        auto *stats = new QHBoxLayout;
        stats->setSpacing(10);
        auto stat = [&](const QString &val, const QString &lab) {
            auto *tile = new QFrame;
            tile->setObjectName("showMetric");
            tile->setAttribute(Qt::WA_StyledBackground, true);
            auto *b = new QVBoxLayout(tile);
            b->setContentsMargins(14, 11, 14, 11);
            b->setSpacing(2);
            auto *a = new QLabel(val);
            a->setObjectName("showStat");
            auto *l = new QLabel(lab);
            l->setObjectName("showStatLabel");
            l->setWordWrap(true);
            b->addWidget(a);
            b->addWidget(l);
            stats->addWidget(tile, 1);
        };
        stat("3,840+", "Students");
        stat("186+", "Hiring Partners");
        stat("642+", "Active Drives");
        v->addLayout(stats);

        auto *privacy = new QLabel("Protected by salted PBKDF2 authentication and role-based access control.");
        privacy->setObjectName("showPrivacy");
        privacy->setWordWrap(true);
        v->addWidget(privacy);
        v->addStretch(1);
        return f;
    }

    QWidget *field(QVBoxLayout *v, const QString &labelText, QLineEdit *edit, QLabel **labelOut = nullptr) {
        auto *box = new QWidget;
        auto *b = new QVBoxLayout(box);
        b->setContentsMargins(0, 0, 0, 0);
        b->setSpacing(5);
        auto *l = Theme::label(labelText.toUpper(), "eyebrow");
        b->addWidget(l);
        b->addWidget(edit);
        v->addWidget(box);
        if (labelOut) *labelOut = l;
        return box;
    }

    QWidget *buildForm() {
        auto *scroll = new QScrollArea;
        scroll->setObjectName("authFormScroll");
        scroll->setMinimumWidth(0);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        auto *side = new LandingCanvas;
        scroll->setWidget(side);
        side->setObjectName("authCanvas");
        formOuterLayout = new QVBoxLayout(side);
        auto *outer = formOuterLayout;
        outer->setContentsMargins(40, 30, 40, 30);
        outer->addStretch();

        auto *c = new QFrame;
        c->setObjectName("authCard");
        c->setAttribute(Qt::WA_StyledBackground, true);
        c->setMinimumWidth(0);
        c->setMaximumWidth(476);
        c->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto *glow = new QGraphicsDropShadowEffect(c);
        glow->setBlurRadius(38);
        glow->setOffset(0, 10);
        glow->setColor(QColor(16, 185, 129, 45));
        c->setGraphicsEffect(glow);
        cardLayout = Theme::vbox(c, 32, 14);
        auto *v = cardLayout;

        homeButton = new QPushButton("← Back to PlaceBridge");
        homeButton->setObjectName("authBackLink");
        homeButton->setCursor(Qt::PointingHandCursor);
        homeButton->setMinimumHeight(32);
        v->addWidget(homeButton, 0, Qt::AlignLeft);
        connect(homeButton, &QPushButton::clicked, this, [this]() {
            if (viewStack && landingView) viewStack->setCurrentWidget(landingView);
        });

        title = Theme::label("", "bigName");
        QFont titleFont(Theme::serif(), 24, QFont::Bold);
        title->setFont(titleFont);
        sub = Theme::label("", "muted", nullptr, true);
        v->addWidget(title);
        v->addWidget(sub);

        // role selector
        auto *roles = new Theme::ResponsiveGrid(175, 10);
        auto *grp = new QButtonGroup(this);
        for (const QString &r : QStringList{ "Student", "Recruiter", "Department Coordinator", "Admin" }) {
            auto *b = Theme::button(r, "role");
            b->setObjectName("role_" + r.toLower().replace(' ', '_'));
            b->setMinimumHeight(42);
            b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            b->setChecked(r == "Student");
            grp->addButton(b);
            roleButtons.insert(r, b);
            roles->addWidget(b);
            connect(b, &QPushButton::clicked, this, [this, r]() { applyRole(r); });
        }
        v->addWidget(roles);

        nameEdit = new QLineEdit; nameEdit->setObjectName("loginName"); nameEdit->setPlaceholderText("Your full name"); nameEdit->setMinimumHeight(42);
        extraEdit = new QLineEdit; extraEdit->setObjectName("loginDetails"); extraEdit->setMinimumHeight(42);
        emailEdit = new QLineEdit; emailEdit->setObjectName("loginEmail"); emailEdit->setPlaceholderText("name@placebridge.edu"); emailEdit->setMinimumHeight(42);
        pwEdit = new QLineEdit; pwEdit->setObjectName("loginPassword"); pwEdit->setEchoMode(QLineEdit::Password); pwEdit->setPlaceholderText("Password"); pwEdit->setMinimumHeight(42);

        nameBox = field(v, "Full name", nameEdit);
        extraBox = field(v, "Details", extraEdit, &extraLabel);
        field(v, "E-mail address", emailEdit);

        auto *pwRow = new QHBoxLayout;
        pwRow->setSpacing(8);
        pwRow->addWidget(pwEdit, 1);
        showPw = Theme::button("Show", "soft");
        showPw->setCheckable(true);
        showPw->setMinimumHeight(42);
        pwRow->addWidget(showPw);
        auto *pwBox = new QWidget;
        auto *pb = new QVBoxLayout(pwBox);
        pb->setContentsMargins(0, 0, 0, 0);
        pb->setSpacing(5);
        pb->addWidget(Theme::label("PASSWORD", "eyebrow"));
        pb->addLayout(pwRow);
        v->addWidget(pwBox);
        connect(showPw, &QPushButton::toggled, this, [this](bool on) {
            pwEdit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
            showPw->setText(on ? "Hide" : "Show");
        });

        auto *optionsRow = new QHBoxLayout;
        optionsRow->setSpacing(8);
        remember = new QCheckBox("Remember me");
        forgotBtn = Theme::button("Forgot password?", "link");
        optionsRow->addWidget(remember, 1);
        optionsRow->addWidget(forgotBtn);
        v->addLayout(optionsRow);
        connect(forgotBtn, &QPushButton::clicked, this, [this]() {
            RedeemResetCodeDialog dialog(store, emailEdit->text().trimmed(), this);
            if (dialog.exec() != QDialog::Accepted) return;
            pwEdit->clear();
            error->hide();
            Theme::toast(this, "Password updated. Sign in with your new password.");
        });

        error = Theme::label("", "error", nullptr, true);
        error->setObjectName("loginError");
        error->hide();
        v->addWidget(error);

        submitBtn = Theme::button("Sign In →", "primary");
        submitBtn->setObjectName("loginSubmit");
        submitBtn->setMinimumHeight(46);
        submitBtn->setDefault(true);
        v->addWidget(submitBtn);

        toggleBtn = Theme::button("", "link");
        v->addWidget(toggleBtn, 0, Qt::AlignHCenter);

        demoStrip = new QFrame;
        demoStrip->setObjectName("authDemoStrip");
        demoStrip->setAttribute(Qt::WA_StyledBackground, true);
        auto *demoLayout = new QHBoxLayout(demoStrip);
        demoLayout->setContentsMargins(12, 9, 12, 9);
        demoLayout->setSpacing(8);
        hint = Theme::label("", "muted", nullptr, true);
        hint->setObjectName("authDemoText");
        hint->setAlignment(Qt::AlignCenter);
        demoLayout->addWidget(hint, 1);
        v->addWidget(demoStrip);

        connect(submitBtn, &QPushButton::clicked, this, [this]() { submit(); });
        connect(emailEdit, &QLineEdit::returnPressed, this, [this]() { submit(); });
        connect(pwEdit, &QLineEdit::returnPressed, this, [this]() { submit(); });
        connect(toggleBtn, &QPushButton::clicked, this, [this]() {
            createMode = !createMode;
            error->hide();
            applyMode();
        });

        auto *centerRow = new QHBoxLayout;
        centerRow->setContentsMargins(0, 0, 0, 0);
        centerRow->setSpacing(0);
        centerRow->addStretch(1);
        centerRow->addWidget(c, 999);
        centerRow->addStretch(1);
        outer->addLayout(centerRow);
        outer->addStretch();
        return scroll;
    }

    void applyRole(const QString &r) {
        role = r;
        if (roleButtons.contains(r) && roleButtons[r]) roleButtons[r]->setChecked(true);
        if (r == "Student") extraLabel->setText("COURSE / BRANCH");
        else if (r == "Recruiter") extraLabel->setText("COMPANY NAME");
        else if (r == "Department Coordinator") extraLabel->setText("BRANCH");
        else extraLabel->setText("EMPLOYEE ID");
        extraEdit->setPlaceholderText(r == "Student" ? "e.g. B.Tech Computer Science"
            : (r == "Recruiter" ? "e.g. Accenture"
                : (r == "Department Coordinator" ? "e.g. Computer Science" : "e.g. PO-2024")));
        if (r == "Student") hint->setText("Demo student: rahul.sharma@placebridge.edu / student123");
        else if (r == "Recruiter") hint->setText("Demo recruiter: recruiter@accenture.com / recruit123");
        else if (r == "Department Coordinator")
            hint->setText("Coordinator accounts are issued by the placement office.");
        else hint->setText("Demo admin: officer@placebridge.edu / admin123");
        error->hide();
    }

    void applyMode() {
        title->setText(createMode ? "Create your profile" : "Welcome back");
        sub->setText(createMode ? "Register a new PlaceBridge account for the 2026 season."
                                : "Sign in to continue to your PlaceBridge workspace.");
        nameBox->setVisible(createMode);
        extraBox->setVisible(createMode);
        submitBtn->setText(createMode ? tr("Create Account →") : tr("Sign In →"));
        toggleBtn->setText(createMode ? "Already registered? Sign in" : "New here? Create a profile");
        if (demoStrip) demoStrip->setVisible(!createMode);
        hint->setVisible(!createMode);
        forgotBtn->setVisible(!createMode);
    }

    void showError(const QString &m) { error->setText(m); error->show(); }

    void submit() {
        const QString email = emailEdit->text().trimmed();
        const QString pw = pwEdit->text();
        const QString accountRole = role;

        const QString emailError = Validator::emailError(email);
        if (!emailError.isEmpty()) return showError(emailError);
        if (createMode) {
            if (role == "Admin" || role == "Department Coordinator")
                return showError("Admin and Department Coordinator accounts cannot be self-registered. Sign in as an Admin and create them in Settings.");
            const QString nameError = Validator::requiredTextError(nameEdit->text(), "your full name");
            if (!nameError.isEmpty()) return showError(nameError);
            const QString passwordError = Validator::passwordError(pw);
            if (!passwordError.isEmpty()) return showError(passwordError);
            if (role != "Admin" && extraEdit->text().trimmed().isEmpty())
                return showError(role == "Student" ? "Please enter your course."
                    : (role == "Recruiter" ? "Please enter your company name." : "Please enter your branch."));
            const QString err = store->registerAccount(email, pw, accountRole, nameEdit->text().trimmed(), extraEdit->text().trimmed());
            if (!err.isEmpty()) return showError(err);
            store->setActor(email);
            if (role == "Student" &&
                !store->addStudent(Student(nameEdit->text().trimmed(), email, extraEdit->text().trimmed()))) {
                store->setActor({});
                return showError("Could not create the student record. Contact the placement office.");
            }
        }

        const int secondsLeft = store->loginLockoutSeconds(email);
        if (secondsLeft > 0) return beginLockout(email, secondsLeft);
        const QSettings settings;
        if (settings.value("network/enabled", false).toBool()) {
            const QUrl endpoint(settings.value("network/endpoint", "http://127.0.0.1:8080").toString());
            QHostAddress serverAddress;
            const bool loopback = endpoint.host() == "localhost" ||
                (serverAddress.setAddress(endpoint.host()) && serverAddress.isLoopback());
            if (!endpoint.isValid() || endpoint.scheme() != "http" || !loopback)
                return showError("The REST server must use a valid localhost URL (HTTP credentials are not sent to remote hosts).");
            submitBtn->setEnabled(false);
            error->setText("Authenticating with the PlaceBridge server…");
            error->show();
            restClient = new RestClient(endpoint, this);
            QNetworkReply *reply = restClient->login(email, pw);
            connect(reply, &QNetworkReply::finished, this, [this, reply, email, accountRole]() {
                const QNetworkReply::NetworkError networkError = reply->error();
                const QByteArray payload = reply->readAll();
                const int lockout = store->loginLockoutSeconds(email);
                reply->deleteLater();
                submitBtn->setEnabled(true);
                if (networkError != QNetworkReply::NoError) {
                    if (lockout > 0) beginLockout(email, lockout);
                    else showError("Server sign-in failed. Check the server address and credentials.");
                    return;
                }
                const QJsonObject response = QJsonDocument::fromJson(payload).object();
                const QString token = response.value("token").toString();
                if (token.isEmpty()) return showError("The server returned an invalid sign-in response.");
                restClient->setToken(token);
                const auto account = store->findAccount(email);
                if (!account) {
                    restClient->logout();
                    return showError("Server sign-in succeeded, but this desktop is not connected to the same PlaceBridge data store.");
                }
                if (account->role != accountRole) {
                    restClient->logout();
                    return showError(QString("This account is registered as %1. Please select that role above.")
                                         .arg(account->role));
                }
                finishSignIn(account->email);
            });
            return;
        }
        const auto acc = store->authenticate(email, pw);
        if (!acc) {
            const int seconds = store->recordFailedLogin(email);
            if (seconds > 0) return beginLockout(email, seconds);
            return showError("Incorrect e-mail or password.");
        }
        if (acc->role != accountRole)
            return showError(QString("This account is registered as %1. Please select that role above.").arg(acc->role));

        finishSignIn(acc->email);
    }

    void finishSignIn(const QString &email) {
        store->setActor(email);
        store->logActivity("login", "Signed in");
        QSettings s;
        if (remember->isChecked()) s.setValue("lastEmail", email);
        else s.remove("lastEmail");
        error->hide();
        emit authenticated(email);
    }

    void beginLockout(const QString &email, int seconds) {
        lockedEmail = email;
        lockoutSeconds = seconds;
        submitBtn->setEnabled(false);
        error->setText(QString("Too many failed attempts. Try again in %1 seconds.").arg(seconds));
        error->show();
        if (!lockoutTimer->isActive()) lockoutTimer->start();
    }
};

#endif // LOGIN_PAGE_H
