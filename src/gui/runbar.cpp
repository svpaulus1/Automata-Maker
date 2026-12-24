#include "runbar.h"
#include "theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

RunBar::RunBar(QWidget * parent) : QWidget(parent)
{
    input_ = new QLineEdit;
    input_->setObjectName("input");
    input_->setPlaceholderText(tr("Input string (leave empty for the empty string)"));
    input_->setClearButtonEnabled(true);
    input_->setMinimumWidth(180);
    auto * run_button = new QPushButton(tr("Run"));
    run_button->setObjectName("primary");

    auto button = [&](theme::Icon icon, const QString & tip, void (RunBar::*slot)())
    {
        auto * b = new QToolButton;
        b->setIcon(theme::icon(icon));
        b->setIconSize(QSize(20, 20));
        b->setToolTip(tip);
        b->setAccessibleName(tip);
        connect(b, &QToolButton::clicked, this, slot);
        return b;
    };
    first_ = button(theme::Icon::FIRST, tr("Back to the start"), &RunBar::toStart);
    back_ = button(theme::Icon::BACK, tr("One step back"), &RunBar::stepBack);
    play_ = button(theme::Icon::PLAY, tr("Play or pause"), &RunBar::togglePlay);
    next_ = button(theme::Icon::NEXT, tr("One step forward"), &RunBar::stepForward);
    last_ = button(theme::Icon::LAST, tr("Skip to the result"), &RunBar::toEnd);

    speed_ = new QSlider(Qt::Horizontal);
    speed_->setRange(1, 10);
    speed_->setValue(5);
    speed_->setFixedWidth(100);
    speed_->setToolTip(tr("Playback speed"));
    speed_->setAccessibleName(tr("Playback speed"));
    position_ = new QLabel;
    position_->setObjectName("hint");
    position_->setMinimumWidth(86);

    badge_ = new QLabel;
    summary_ = new QLabel;
    summary_->setTextFormat(Qt::PlainText);
    summary_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    summary_->setWordWrap(true);
    summary_->setMinimumHeight(24);             // no jump when the badge appears

    auto * controls = new QHBoxLayout;
    controls->setSpacing(6);
    controls->addWidget(new QLabel(tr("Input")));
    controls->addWidget(input_, 1);
    controls->addWidget(run_button);
    controls->addSpacing(12);
    for (QToolButton * b : {first_, back_, play_, next_, last_}) controls->addWidget(b);
    controls->addSpacing(12);
    controls->addWidget(new QLabel(tr("Speed")));
    controls->addWidget(speed_);
    controls->addSpacing(12);
    controls->addWidget(position_);

    auto * result = new QHBoxLayout;
    result->setSpacing(10);
    result->addWidget(badge_, 0, Qt::AlignTop);
    result->addWidget(summary_, 1);

    auto * box = new QVBoxLayout(this);
    box->setContentsMargins(12, 8, 12, 10);
    box->addLayout(controls);
    box->addLayout(result);

    connect(run_button, &QPushButton::clicked, this, &RunBar::run);
    connect(input_, &QLineEdit::returnPressed, this, &RunBar::run);
    connect(input_, &QLineEdit::textChanged, this, &RunBar::reset);
    connect(speed_, &QSlider::valueChanged, this, [this] { timer_.setInterval(interval()); });
    connect(&timer_, &QTimer::timeout, this, [this]
    {
        if (index_ + 1 < count_) show(index_ + 1, interval() * 7 / 10);
        if (index_ + 1 >= count_) { timer_.stop(); refresh(); }
    });
    refresh();
}

QString RunBar::input() const { return input_->text().trimmed(); }

void RunBar::setInput(const QString & text)
{
    input_->setText(text);
    reset();
}

void RunBar::setSpeed(int speed) { speed_->setValue(speed); }

int RunBar::interval() const
{
    return int(1500 * std::pow(0.70, speed_->value() - 1));     // 1500 .. 60 ms
}

void RunBar::load(int count, core::Verdict verdict, const QString & summary)
{
    timer_.stop();
    loaded_ = true;
    error_ = false;
    count_ = count;
    verdict_ = verdict;
    text_ = summary;
    index_ = -1;
    if (count_ > 0) show(0, 0);
    refresh();
}

void RunBar::showError(const QString & message)
{
    reset();
    error_ = true;
    text_ = message;
    refresh();
}

void RunBar::reset()
{
    timer_.stop();
    const bool had = loaded_;
    loaded_ = error_ = false;
    count_ = 0;
    index_ = -1;
    text_.clear();
    refresh();
    if (had) emit stepChanged(-1, 0);
}

bool RunBar::ensureLoaded()
{
    if (loaded_) return false;                  // nothing new
    emit runRequested();
    return loaded_;
}

void RunBar::run()
{
    reset();
    if (!ensureLoaded() || count_ < 2) return;
    timer_.start(interval());
    refresh();
}

void RunBar::togglePlay()
{
    if (timer_.isActive()) timer_.stop();
    else if (!loaded_ || index_ + 1 >= count_) { run(); return; }
    else timer_.start(interval());
    refresh();
}

void RunBar::stepForward()
{
    timer_.stop();
    if (!ensureLoaded() && index_ + 1 < count_) show(index_ + 1, 350);
    refresh();
}

void RunBar::stepBack() { goTo(index_ - 1); }
void RunBar::toStart() { goTo(0); }

void RunBar::toEnd()
{
    ensureLoaded();
    goTo(count_ - 1);
}

void RunBar::goTo(int index)
{
    timer_.stop();
    if (index >= 0 && index < count_ && index != index_) show(index, 0);
    refresh();
}

void RunBar::show(int index, int msec)
{
    index_ = index;
    refresh();
    emit stepChanged(index, msec);
}

QString RunBar::verdictText() const { return badge_->text(); }

void RunBar::refresh()
{
    const bool at_end = loaded_ && index_ + 1 >= count_;
    first_->setEnabled(index_ > 0);
    back_->setEnabled(index_ > 0);
    next_->setEnabled(!loaded_ || !at_end);
    last_->setEnabled(!loaded_ || !at_end);
    play_->setIcon(theme::icon(timer_.isActive() ? theme::Icon::PAUSE : theme::Icon::PLAY));
    position_->setText(count_ > 0 ? tr("Step %1 of %2").arg(index_).arg(count_ - 1) : QString());

    auto badge = [&](const QString & text, const QColor & ink, const QColor & back)
    {
        badge_->setText(text);
        badge_->setVisible(!text.isEmpty());
        badge_->setStyleSheet(QString("QLabel { color: %1; background: %2; border-radius: 6px;"
                                      " padding: 2px 10px; font-weight: 600; }")
                                  .arg(ink.name(), back.name()));
    };
    if (error_) badge(tr("Cannot run"), theme::BAD, theme::BAD_SOFT);
    else if (!at_end) badge(QString(), theme::INK, theme::PAPER);
    else if (verdict_ == core::Verdict::ACCEPTED) badge(tr("Accepted"), theme::GOOD, theme::GOOD_SOFT);
    else if (verdict_ == core::Verdict::REJECTED) badge(tr("Rejected"), theme::BAD, theme::BAD_SOFT);
    else badge(tr("Undecided"), theme::ACTIVE_INK, theme::ACTIVE);
    summary_->setText(error_ || at_end ? text_
                      : timer_.isActive() ? tr("Running...")
                      : loaded_ ? tr("Paused. Step on, or skip to the result.") : tr("Press Enter or Run to start."));
}
