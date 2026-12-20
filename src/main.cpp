#include "KeyboardPanel.h"

#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QVBoxLayout>
#include <QWidget>

namespace {

class TapFilter : public QObject {
public:
    explicit TapFilter(QObject* parent = nullptr) : QObject(parent) {}

    std::function<void(QLineEdit*)> onTap;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::MouseButtonPress) {
            if (auto* field = qobject_cast<QLineEdit*>(watched)) {
                if (onTap) {
                    onTap(field);
                }
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    auto* window = new QWidget;
    window->setWindowTitle(QStringLiteral("Hydraero Input (demo)"));
    window->resize(1280, 900);

    auto* root = new QVBoxLayout(window);
    auto* title = new QLabel(QStringLiteral("Tap a field to raise the keyboard"), window);
    root->addWidget(title);

    auto* user = new QLineEdit(window);
    user->setPlaceholderText(QStringLiteral("用户名"));
    user->setObjectName(QStringLiteral("demoUser"));
    root->addWidget(user);
    auto* password = new QLineEdit(window);
    password->setPlaceholderText(QStringLiteral("密码"));
    password->setEchoMode(QLineEdit::Password);
    password->setObjectName(QStringLiteral("demoPassword"));
    root->addWidget(password);
    auto* code = new QLineEdit(window);
    code->setPlaceholderText(QStringLiteral("恢复码"));
    code->setObjectName(QStringLiteral("demoCode"));
    root->addWidget(code);

    auto* panel = new KeyboardPanel(window);
    root->addWidget(panel, 1);

    const auto attach = [&panel, user, password, code](QLineEdit* field) {
        KeyboardPanel::FieldKind kind = KeyboardPanel::FieldKind::Plain;
        if (field == user) {
            kind = KeyboardPanel::FieldKind::Username;
        } else if (field == password) {
            kind = KeyboardPanel::FieldKind::Password;
        } else if (field == code) {
            kind = KeyboardPanel::FieldKind::Code;
        }
        panel->attachField(field, kind);
    };
    auto* filter = new TapFilter(window);
    filter->onTap = [attach](QLineEdit* field) { attach(field); };
    user->installEventFilter(filter);
    password->installEventFilter(filter);
    code->installEventFilter(filter);

    window->show();
    return app.exec();
}
