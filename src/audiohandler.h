#pragma once

#include <QObject>
#include <QAudioSink>
#include <QAudioSource>
#include <QIODevice>

/**
 * AudioHandler
 *
 * Manages audio I/O for KRemote:
 *   RX — plays PCM audio received from the radio through the device speaker.
 *   TX — captures microphone data and emits it when PTT is active.
 *
 * Audio format: 8 kHz, 16-bit signed PCM, mono.
 */
class AudioHandler : public QObject
{
    Q_OBJECT

public:
    explicit AudioHandler(QObject *parent = nullptr);
    ~AudioHandler() override;

public slots:
    void playAudio(const QByteArray &pcm);
    void setTransmitting(bool tx);

signals:
    void audioDataCaptured(const QByteArray &pcm);

private slots:
    void onMicReadyRead();

private:
    static QAudioFormat radioFormat();

    QAudioSink   *m_sink   = nullptr;
    QAudioSource *m_source = nullptr;
    QIODevice    *m_rxDev  = nullptr;
    QIODevice    *m_txDev  = nullptr;
    bool          m_tx     = false;
};
