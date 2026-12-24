#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <unistd.h>

extern "C" const char _binary_payload_pkg_start[], _binary_payload_pkg_end[];

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QDialog window;
    window.setWindowTitle("Установить Диктуй · Тест");
    window.setFixedWidth(490);
    auto layout = new QVBoxLayout(&window);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(18);
    layout->addWidget(new QLabel("<h2>Диктуй · Тест</h2>"));
    auto info = new QLabel("Установить пакет diktui-testing для всех пользователей через pacman? "
                           "Система запросит пароль и при необходимости установит зависимости.\n\n"
                           "Тестовая версия хранит настройки и модель отдельно. "
                           "После запуска скачайте модель (243 МиБ).");
    info->setWordWrap(true);
    info->setFixedWidth(442);
    info->setMinimumHeight(info->heightForWidth(442) + 10);
    layout->addWidget(info);
    auto progress = new QProgressBar;
    progress->setRange(0, 0);
    progress->hide();
    layout->addWidget(progress);
    auto install = new QPushButton("Установить и открыть");
    layout->addWidget(install);

    QTemporaryDir temp;
    QProcess job;
    job.setProcessChannelMode(QProcess::MergedChannels);
    auto fail = [&](QString message) {
        progress->hide();
        install->setEnabled(true);
        QMessageBox box(QMessageBox::Warning, "Диктуй · Тест", message, QMessageBox::Ok, &window);
        box.setDetailedText(QString::fromUtf8(job.readAll()).right(3000));
        box.exec();
    };
    QObject::connect(&job, &QProcess::errorOccurred, [&](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) fail(job.errorString());
    });
    QObject::connect(&job, &QProcess::finished, [&](int code, QProcess::ExitStatus exit) {
        if (code || exit != QProcess::NormalExit)
            fail("Установка не завершена. Проверьте разрешение на установку и доступ к сети.");
        else if (QProcess::startDetached("/usr/bin/diktui-testing", {}))
            window.accept();
        else
            fail("Пакет установлен. Откройте «Диктуй · Тест» из меню приложений.");
    });
    QObject::connect(install, &QPushButton::clicked, [&] {
        if (!temp.isValid() || getuid() == 0) {
            fail("Запустите установщик от обычного пользователя с доступной временной папкой.");
            return;
        }
        QFile package(temp.filePath("diktui-testing.pkg.tar.zst"));
        const auto size = _binary_payload_pkg_end - _binary_payload_pkg_start;
        if (!package.open(QIODevice::WriteOnly) || package.write(_binary_payload_pkg_start, size) != size
            || !package.flush()) {
            fail("Не удалось распаковать пакет. Проверьте свободное место.");
            return;
        }
        package.close();
        install->setEnabled(false);
        progress->show();
        const QStringList command{"/usr/bin/pacman", "-U", "--needed", "--noconfirm", "--", package.fileName()};
        QProcess::execute("/usr/bin/omarchy-shell", {"-q", "omarchy.polkit", "expect", command.join(' '),
                          "Диктуй запрашивает установку тестового пакета через pacman"});
        job.start("/usr/bin/pkexec", command);
    });
    window.adjustSize();
    window.show();
    return app.exec();
}
