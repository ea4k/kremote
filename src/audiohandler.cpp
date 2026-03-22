#include "audiohandler.h"

#include <QAudioFormat>
#include <QMediaDevices>
#include <QAudioDevice>
#include <QDebug>

// -----------------------------------------------------------------------
// Audio format: 8 kHz / 16-bit signed PCM / mono
// Matches the typical wfview narrow-band audio stream.
// -----------------------------------------------------------------------
QAudioFormat AudioHandler::radioFormat()
{
    QAudioFormat fmt;
    fmt.setSampleRate(8000);
    fmt.setChannelCount(1);
    fmt.setSampleFormat(QAudioFormat::Int16);
    return fmt;
}

AudioHandler::AudioHandler(QObject *parent)
    : QObject(parent)
{
    QAudioFormat fmt = radioFormat();

    // ---- Output (speaker / RX audio) -----------------------------------
    QAudioDevice outDev = QMediaDevices::defaultAudioOutput();
    if (!outDev.isNull() && outDev.isFormatSupported(fmt)) {
        m_sink  = new QAudioSink(outDev, fmt, this);
        m_rxDev = m_sink->start();
        if (!m_rxDev)
            qWarning() << "[kremote] Failed to open audio output";
    } else {
        qWarning() << "[kremote] No suitable audio output device found";
    }

    // ---- Input (microphone / TX audio) ---------------------------------
    QAudioDevice inDev = QMediaDevices::defaultAudioInput();
    if (!inDev.isNull() && inDev.isFormatSupported(fmt)) {
        m_source = new QAudioSource(inDev, fmt, this);
    } else {
        qWarning() << "[kremote] No suitable audio input device found";
    }
}

AudioHandler::~AudioHandler()
{
    if (m_tx)
        setTransmitting(false);
}

// -----------------------------------------------------------------------
// Slots
// -----------------------------------------------------------------------

void AudioHandler::playAudio(const QByteArray &pcm)
{
    if (!m_rxDev || !m_sink || m_tx || pcm.isEmpty()) return;
    m_rxDev->write(pcm);
}

void AudioHandler::setTransmitting(bool tx)
{
    if (m_tx == tx) return;
    m_tx = tx;

    if (tx) {
        // --- Start TX: suspend speaker, open microphone -----------------
        if (m_sink)
            m_sink->suspend();

        if (m_source) {
            m_txDev = m_source->start();
            if (m_txDev) {
                connect(m_txDev, &QIODevice::readyRead,
                        this,    &AudioHandler::onMicReadyRead);
            } else {
                qWarning() << "[kremote] Failed to open microphone";
            }
        }
    } else {
        // --- End TX: close microphone, resume speaker -------------------
        if (m_source) {
            if (m_txDev) {
                disconnect(m_txDev, nullptr, this, nullptr);
                m_txDev = nullptr;
            }
            m_source->stop();
        }

        if (m_sink && m_rxDev)
            m_sink->resume();
    }
}

void AudioHandler::onMicReadyRead()
{
    if (!m_txDev || !m_tx) return;
    QByteArray data = m_txDev->readAll();
    if (!data.isEmpty())
        emit audioDataCaptured(data);
}
