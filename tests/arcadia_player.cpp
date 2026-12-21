// Modified by Kraken contributors, 2026-12-20.
// SPDX-License-Identifier: GPL-2.0-only

// Exercise the actual Windows player without a PS3 title, keys or firmware.
// Pass the path to Arcadia's original four-second Power On movie.
#include "../kraken/ArcadiaStartup.h"

#include <QtCore/QFileInfo>
#include <QtCore/QEventLoop>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtGui/QWindow>

#include <iostream>

class UpdateCounter final : public QObject
{
public:
	int updates = 0;

	bool eventFilter(QObject*, QEvent* event) override
	{
		// QRasterWindow dispatches paintEvent directly from UpdateRequest.
		// A filter sees QEvent::Paint only when the window is exposed.
		if (event->type() == QEvent::UpdateRequest)
			++updates;
		return false;
	}
};

static bool play(QWindow& window, const QString& movie, int expected_ms)
{
	QTemporaryDir logs;
	if (!logs.isValid())
		return false;
	ArcadiaStartup::Launch request;
	if (!movie.isEmpty() && !request.parse(movie.toStdWString(), "0"))
		return false;

	const WId game_id = window.winId();
	ArcadiaStartup::Prepare(std::move(request), logs.path().toStdString());
	if (!expected_ms)
		return !ArcadiaStartup::Start(&window, 0);

	if (!ArcadiaStartup::Start(&window, 0) || ArcadiaStartup::Start(&window, 0))
		return false;
	auto* layer = window.findChild<QWindow*>(Qt::FindDirectChildrenOnly);
	if (!layer || layer->parent() != &window)
		return false;
	UpdateCounter counter;
	layer->installEventFilter(&counter);
	QEventLoop loop;
	int resumed = 0;
	ArcadiaStartup::WhenFinished([&]
		{
			++resumed;
			loop.quit();
		});
	QTimer::singleShot(15000, &loop, &QEventLoop::quit);
	loop.exec();
	if (ArcadiaStartup::IsPlaying())
		ArcadiaStartup::Cancel();
	if (resumed != 1 || game_id != window.winId() || !window.isVisible())
		return false;

	QFile log(logs.filePath("startup.log"));
	if (!log.open(QIODevice::ReadOnly))
		return false;
	QList<QByteArray> events;
	qint64 start = 0, elapsed = 0;
	while (!log.atEnd())
	{
		const QByteArray line = log.readLine().trimmed();
		std::cout << line.constData() << '\n';
		const auto fields = line.split(' ');
		if (fields.size() != 3 || fields[2].toLongLong() != QCoreApplication::applicationPid())
			return false;
		events.append(fields[1]);
		if (fields[1] == "film-start")
			start = fields[0].toLongLong();
		if (fields[1] == "film-ended")
			elapsed = fields[0].toLongLong() - start;
	}
	std::cout << counter.updates << " updates in " << elapsed << " ms\n";
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	return events.join(' ') == "boot-start film-start film-ended audio-closed controls-released game-ready" &&
	       counter.updates >= expected_ms / 50 && elapsed >= expected_ms - 20 && elapsed <= expected_ms + 500;
}

int main(int argc, char** argv)
{
	QGuiApplication app(argc, argv);
	if (app.arguments().size() < 2)
		return 1;
	const auto power_on = QFileInfo(app.arguments()[1]).absoluteFilePath();
	QWindow game;
	game.resize(800, 450);
	game.show();
	if (!play(game, power_on + ".missing", 0))
		return 2;
	if (app.arguments().contains("--without-console"))
		return play(game, power_on, 4000) ? 0 : 5;
	if (!play(game, power_on, 9000))
		return 3;
	if (!play(game, {}, 5000))
		return 4;
}
