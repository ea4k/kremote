#pragma once

#include <QObject>
#include <QUdpSocket>
#include <QTimer>
#include <QHostAddress>
#include <QByteArray>
#include <QString>
#include <QStringList>

/**
 * WfviewClient
 *
 * Implements the Icom RS-BA1 v2 remote protocol to communicate with a
 * wfview server. Three UDP ports are used:
 *   ctrl   (default 50001): connection handshake, CI-V commands, keepalive
 *   audio  (default 50002): audio frames (RX/TX)
 *   serial (default 50003): raw CI-V serial data
 */
class WfviewClient : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool    connected     READ isConnected   NOTIFY connectedChanged)
    Q_PROPERTY(double  frequency     READ frequency     NOTIFY frequencyChanged)
    Q_PROPERTY(QString frequencyText READ frequencyText NOTIFY frequencyChanged)
    Q_PROPERTY(bool    ptt           READ ptt           NOTIFY pttChanged)

public:
    explicit WfviewClient(QObject *parent = nullptr);
    ~WfviewClient() override;

    bool    isConnected()   const;
    double  frequency()     const;
    QString frequencyText() const;
    bool    ptt()           const;

    static QStringList availableBands();

public slots:
    void connectToServer(const QString &host, quint16 port = 50001);
    void disconnectFromServer();
    void setPtt(bool on);
    void stepUp(int hz = 1000);
    void stepDown(int hz = 1000);
    void setBand(const QString &band);
    void sendAudio(const QByteArray &pcm);

signals:
    void connectedChanged(bool connected);
    void frequencyChanged(double hz);
    void pttChanged(bool on);
    void errorOccurred(const QString &msg);
    void audioReceived(const QByteArray &pcm);

private slots:
    void onCtrlReadyRead();
    void onAudioReadyRead();
    void onSerialReadyRead();
    void onKeepalive();
    void onConnectTimeout();
    void onPollFreq();

private:
    // Packet builders
    QByteArray makeAyt();
    QByteArray makePacket(uint8_t type, const QByteArray &payload = {});

    // CI-V helpers
    QByteArray civSetFreq(quint64 hz)  const;
    QByteArray civReadFreq()           const;
    QByteArray civSetPtt(bool on)      const;
    QByteArray bcdEncode(quint64 hz)   const;
    quint64    bcdDecode(const QByteArray &b) const;

    // Packet parsers
    void handleCtrlPacket(const QByteArray &pkt);
    void handleAudioPacket(const QByteArray &pkt);
    void handleSerialPacket(const QByteArray &pkt);
    void parseCiv(const QByteArray &data);
    void sendCiv(const QByteArray &civ);

    // Network
    QUdpSocket *m_ctrlSock;
    QUdpSocket *m_audioSock;
    QUdpSocket *m_serialSock;

    QHostAddress m_addr;
    quint16      m_ctrlPort   = 50001;
    quint16      m_audioPort  = 50002;
    quint16      m_serialPort = 50003;

    // Session IDs (6 bytes each, RS-BA1 protocol)
    QByteArray m_myId;
    QByteArray m_srvId;

    // Sequence counters
    quint16 m_ctrlSeq  = 0;
    quint16 m_audioSeq = 0;

    // Timers
    QTimer *m_keepTimer;
    QTimer *m_connTimer;
    QTimer *m_pollTimer;

    // State machine
    enum class State { Idle, Connecting, Connected };
    State m_state = State::Idle;

    // Radio state
    double  m_freq = 14225000.0;
    bool    m_ptt  = false;
};
