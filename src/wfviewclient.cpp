#include "wfviewclient.h"

#include <QNetworkDatagram>
#include <QRandomGenerator>
#include <QtEndian>
#include <QDebug>
#include <QMap>
#include <cstring>

// -----------------------------------------------------------------------
// RS-BA1 packet constants
// -----------------------------------------------------------------------
static constexpr uint8_t MAGIC0         = 0x10;
static constexpr uint8_t MAGIC1         = 0x00;
static constexpr uint8_t PKT_DATA       = 0x00;
static constexpr uint8_t PKT_AYT        = 0x03;  // Are You There
static constexpr uint8_t PKT_IAH        = 0x04;  // I Am Here
static constexpr uint8_t PKT_DISCONNECT = 0x06;
static constexpr uint8_t PKT_AUDIO      = 0x07;

// Full packet header size: magic(2) + len(2) + seq(2) + myId(6) + srvId(6) + type(1) = 19
static constexpr int FULL_HDR = 19;
// Short packet (AYT) size = 16
static constexpr int SHORT_PKT = 16;

// -----------------------------------------------------------------------
// CI-V constants
// -----------------------------------------------------------------------
static constexpr uint8_t CIV_PRE      = 0xFE;
static constexpr uint8_t CIV_EOF      = 0xFD;
static constexpr uint8_t CIV_CTRL     = 0xE0;  // controller address
static constexpr uint8_t CIV_BCAST    = 0x00;  // broadcast to radio
static constexpr uint8_t CIV_CMD_RD_FREQ  = 0x03;
static constexpr uint8_t CIV_CMD_SET_FREQ = 0x05;
static constexpr uint8_t CIV_CMD_PTT      = 0x1C;

// -----------------------------------------------------------------------
// Band → default frequency map
// -----------------------------------------------------------------------
static const QMap<QString, double> s_bandFreqs = {
    { "160m",   1900000.0 },
    { "80m",    3700000.0 },
    { "60m",    5357000.0 },
    { "40m",    7100000.0 },
    { "30m",   10125000.0 },
    { "20m",   14225000.0 },
    { "17m",   18100000.0 },
    { "15m",   21225000.0 },
    { "12m",   24940000.0 },
    { "10m",   28400000.0 },
    { "6m",    51000000.0 },
    { "2m",   145000000.0 },
    { "70cm",  433500000.0 },
};

// =======================================================================
// Constructor / Destructor
// =======================================================================

WfviewClient::WfviewClient(QObject *parent)
    : QObject(parent)
    , m_ctrlSock  (new QUdpSocket(this))
    , m_audioSock (new QUdpSocket(this))
    , m_serialSock(new QUdpSocket(this))
    , m_keepTimer (new QTimer(this))
    , m_connTimer (new QTimer(this))
    , m_pollTimer (new QTimer(this))
{
    // Generate a random 6-byte session ID for this client instance
    m_myId.resize(6);
    for (int i = 0; i < 6; ++i)
        m_myId[i] = static_cast<char>(QRandomGenerator::global()->bounded(256));
    m_srvId.fill(0x00, 6);

    connect(m_ctrlSock,   &QUdpSocket::readyRead, this, &WfviewClient::onCtrlReadyRead);
    connect(m_audioSock,  &QUdpSocket::readyRead, this, &WfviewClient::onAudioReadyRead);
    connect(m_serialSock, &QUdpSocket::readyRead, this, &WfviewClient::onSerialReadyRead);

    m_keepTimer->setInterval(100);          // 100 ms keepalive
    connect(m_keepTimer, &QTimer::timeout, this, &WfviewClient::onKeepalive);

    m_connTimer->setSingleShot(true);
    m_connTimer->setInterval(5000);         // 5 s connection timeout
    connect(m_connTimer, &QTimer::timeout, this, &WfviewClient::onConnectTimeout);

    m_pollTimer->setInterval(500);          // poll frequency every 500 ms
    connect(m_pollTimer, &QTimer::timeout, this, &WfviewClient::onPollFreq);
}

WfviewClient::~WfviewClient()
{
    if (m_state != State::Idle)
        disconnectFromServer();
}

// =======================================================================
// Properties
// =======================================================================

bool WfviewClient::isConnected() const
{
    return m_state == State::Connected;
}

double WfviewClient::frequency() const
{
    return m_freq;
}

QString WfviewClient::frequencyText() const
{
    // Display as "14.225.000" (MHz . kHz . Hz)
    auto hz = static_cast<quint64>(m_freq);
    quint64 mhz   = hz / 1000000ULL;
    quint64 khz   = (hz % 1000000ULL) / 1000ULL;
    quint64 units = hz % 1000ULL;
    return QString("%1.%2.%3")
        .arg(mhz)
        .arg(khz,   3, 10, QChar('0'))
        .arg(units, 3, 10, QChar('0'));
}

bool WfviewClient::ptt() const
{
    return m_ptt;
}

QStringList WfviewClient::availableBands()
{
    // Return in a logical order
    return { "160m","80m","60m","40m","30m","20m","17m","15m","12m","10m","6m","2m","70cm" };
}

// =======================================================================
// Public Slots
// =======================================================================

void WfviewClient::connectToServer(const QString &host, quint16 port)
{
    if (m_state != State::Idle)
        disconnectFromServer();

    m_addr        = QHostAddress(host);
    m_ctrlPort    = port;
    m_audioPort   = static_cast<quint16>(port + 1);
    m_serialPort  = static_cast<quint16>(port + 2);
    m_ctrlSeq     = 0;
    m_audioSeq    = 0;

    m_ctrlSock->bind(QHostAddress::AnyIPv4, 0);
    m_audioSock->bind(QHostAddress::AnyIPv4, 0);
    m_serialSock->bind(QHostAddress::AnyIPv4, 0);

    m_state = State::Connecting;
    m_connTimer->start();
    m_ctrlSock->writeDatagram(makeAyt(), m_addr, m_ctrlPort);

    qDebug() << "[kremote] AYT ->" << host << ":" << port;
}

void WfviewClient::disconnectFromServer()
{
    m_keepTimer->stop();
    m_pollTimer->stop();
    m_connTimer->stop();

    if (m_state == State::Connected)
        m_ctrlSock->writeDatagram(makePacket(PKT_DISCONNECT), m_addr, m_ctrlPort);

    m_ctrlSock->close();
    m_audioSock->close();
    m_serialSock->close();

    m_srvId.fill(0x00, 6);
    m_ctrlSeq = 0;

    bool wasConnected = (m_state == State::Connected);
    m_state = State::Idle;
    if (wasConnected)
        emit connectedChanged(false);
}

void WfviewClient::setPtt(bool on)
{
    if (m_ptt == on) return;
    m_ptt = on;
    sendCiv(civSetPtt(on));
    emit pttChanged(m_ptt);
}

void WfviewClient::stepUp(int hz)
{
    double newFreq = m_freq + hz;
    sendCiv(civSetFreq(static_cast<quint64>(newFreq)));
    m_freq = newFreq;
    emit frequencyChanged(m_freq);
}

void WfviewClient::stepDown(int hz)
{
    double newFreq = m_freq - hz;
    if (newFreq < 1.0) newFreq = 1.0;
    sendCiv(civSetFreq(static_cast<quint64>(newFreq)));
    m_freq = newFreq;
    emit frequencyChanged(m_freq);
}

void WfviewClient::setBand(const QString &band)
{
    if (!s_bandFreqs.contains(band)) return;
    double freq = s_bandFreqs.value(band);
    sendCiv(civSetFreq(static_cast<quint64>(freq)));
    m_freq = freq;
    emit frequencyChanged(m_freq);
}

void WfviewClient::sendAudio(const QByteArray &pcm)
{
    if (m_state != State::Connected || !m_ptt || pcm.isEmpty()) return;

    int total = FULL_HDR + pcm.size();
    QByteArray pkt(total, '\x00');
    pkt[0] = static_cast<char>(MAGIC0);
    pkt[1] = static_cast<char>(MAGIC1);
    qToLittleEndian<quint16>(static_cast<quint16>(total),
                             reinterpret_cast<uchar*>(pkt.data() + 2));
    qToLittleEndian<quint16>(m_audioSeq++,
                             reinterpret_cast<uchar*>(pkt.data() + 4));
    std::memcpy(pkt.data() + 6,  m_myId.constData(),  6);
    std::memcpy(pkt.data() + 12, m_srvId.constData(), 6);
    pkt[18] = static_cast<char>(PKT_AUDIO);
    pkt.replace(19, pcm.size(), pcm);

    m_audioSock->writeDatagram(pkt, m_addr, m_audioPort);
}

// =======================================================================
// Private Slots
// =======================================================================

void WfviewClient::onCtrlReadyRead()
{
    while (m_ctrlSock->hasPendingDatagrams()) {
        QNetworkDatagram dg = m_ctrlSock->receiveDatagram();
        handleCtrlPacket(dg.data());
    }
}

void WfviewClient::onAudioReadyRead()
{
    while (m_audioSock->hasPendingDatagrams()) {
        QNetworkDatagram dg = m_audioSock->receiveDatagram();
        handleAudioPacket(dg.data());
    }
}

void WfviewClient::onSerialReadyRead()
{
    while (m_serialSock->hasPendingDatagrams()) {
        QNetworkDatagram dg = m_serialSock->receiveDatagram();
        handleSerialPacket(dg.data());
    }
}

void WfviewClient::onKeepalive()
{
    if (m_state != State::Connected) return;
    m_ctrlSock->writeDatagram(makePacket(PKT_DATA), m_addr, m_ctrlPort);
}

void WfviewClient::onConnectTimeout()
{
    m_ctrlSock->close();
    m_audioSock->close();
    m_serialSock->close();
    m_state = State::Idle;
    emit errorOccurred(tr("Tiempo de espera agotado — el servidor no responde"));
}

void WfviewClient::onPollFreq()
{
    sendCiv(civReadFreq());
}

// =======================================================================
// Packet parsers
// =======================================================================

void WfviewClient::handleCtrlPacket(const QByteArray &pkt)
{
    if (pkt.size() < 6) return;
    if (static_cast<uint8_t>(pkt[0]) != MAGIC0 ||
        static_cast<uint8_t>(pkt[1]) != MAGIC1) return;

    // Determine type:
    //   Short packet (16 bytes): type at offset 14
    //   Full  packet (≥19 bytes): type at offset 18
    quint16 len = qFromLittleEndian<quint16>(
        reinterpret_cast<const uchar*>(pkt.constData() + 2));

    uint8_t type = 0;
    if (len <= SHORT_PKT && pkt.size() >= 15) {
        type = static_cast<uint8_t>(pkt[14]);
    } else if (pkt.size() >= FULL_HDR) {
        type = static_cast<uint8_t>(pkt[18]);
    }

    switch (type) {
    case PKT_IAH:
        // Server ID is in the sendId field of the server's packet (offset 6)
        if (pkt.size() >= 12)
            m_srvId = pkt.mid(6, 6);
        m_connTimer->stop();
        if (m_state != State::Connected) {
            m_state = State::Connected;
            m_keepTimer->start();
            m_pollTimer->start();
            emit connectedChanged(true);
            qDebug() << "[kremote] Conectado al servidor";
            // Request current frequency immediately
            sendCiv(civReadFreq());
        }
        break;

    case PKT_DISCONNECT:
        qDebug() << "[kremote] Servidor cerró la conexión";
        disconnectFromServer();
        break;

    default:
        break;
    }
}

void WfviewClient::handleAudioPacket(const QByteArray &pkt)
{
    if (pkt.size() <= FULL_HDR) return;
    emit audioReceived(pkt.mid(FULL_HDR));
}

void WfviewClient::handleSerialPacket(const QByteArray &pkt)
{
    if (pkt.size() <= FULL_HDR) return;
    parseCiv(pkt.mid(FULL_HDR));
}

void WfviewClient::parseCiv(const QByteArray &data)
{
    // Scan for CI-V frequency response frames:
    //   FE FE dst src 03 [5-byte BCD freq] FD
    for (int i = 0; i < data.size() - 1; ++i) {
        if (static_cast<uint8_t>(data[i])   != CIV_PRE ||
            static_cast<uint8_t>(data[i+1]) != CIV_PRE)
            continue;

        // i+4 = command byte
        if (i + 4 >= data.size()) break;
        uint8_t cmd = static_cast<uint8_t>(data[i + 4]);

        if (cmd == CIV_CMD_RD_FREQ && i + 9 < data.size()) {
            QByteArray freqBytes = data.mid(i + 5, 5);
            quint64 hz = bcdDecode(freqBytes);
            if (hz > 0 && hz != static_cast<quint64>(m_freq)) {
                m_freq = static_cast<double>(hz);
                emit frequencyChanged(m_freq);
            }
        }
    }
}

void WfviewClient::sendCiv(const QByteArray &civ)
{
    if (m_state != State::Connected) return;
    m_serialSock->writeDatagram(makePacket(PKT_DATA, civ), m_addr, m_serialPort);
}

// =======================================================================
// Packet builders
// =======================================================================

QByteArray WfviewClient::makeAyt()
{
    // Minimal 16-byte Are-You-There packet
    QByteArray pkt(SHORT_PKT, '\x00');
    pkt[0] = static_cast<char>(MAGIC0);
    pkt[1] = static_cast<char>(MAGIC1);
    qToLittleEndian<quint16>(SHORT_PKT, reinterpret_cast<uchar*>(pkt.data() + 2));
    qToLittleEndian<quint16>(m_ctrlSeq++, reinterpret_cast<uchar*>(pkt.data() + 4));
    std::memcpy(pkt.data() + 6, m_myId.constData(), 6);
    pkt[14] = static_cast<char>(PKT_AYT);
    return pkt;
}

QByteArray WfviewClient::makePacket(uint8_t type, const QByteArray &payload)
{
    int total = FULL_HDR + payload.size();
    QByteArray pkt(total, '\x00');
    pkt[0] = static_cast<char>(MAGIC0);
    pkt[1] = static_cast<char>(MAGIC1);
    qToLittleEndian<quint16>(static_cast<quint16>(total),
                             reinterpret_cast<uchar*>(pkt.data() + 2));
    qToLittleEndian<quint16>(m_ctrlSeq++,
                             reinterpret_cast<uchar*>(pkt.data() + 4));
    std::memcpy(pkt.data() + 6,  m_myId.constData(),  6);
    std::memcpy(pkt.data() + 12, m_srvId.constData(), 6);
    pkt[18] = static_cast<char>(type);
    if (!payload.isEmpty())
        pkt.replace(19, payload.size(), payload);
    return pkt;
}

// =======================================================================
// CI-V helpers
// =======================================================================

QByteArray WfviewClient::civSetFreq(quint64 hz) const
{
    QByteArray civ;
    civ.append(static_cast<char>(CIV_PRE));
    civ.append(static_cast<char>(CIV_PRE));
    civ.append(static_cast<char>(CIV_BCAST));
    civ.append(static_cast<char>(CIV_CTRL));
    civ.append(static_cast<char>(CIV_CMD_SET_FREQ));
    civ.append(bcdEncode(hz));
    civ.append(static_cast<char>(CIV_EOF));
    return civ;
}

QByteArray WfviewClient::civReadFreq() const
{
    QByteArray civ;
    civ.append(static_cast<char>(CIV_PRE));
    civ.append(static_cast<char>(CIV_PRE));
    civ.append(static_cast<char>(CIV_BCAST));
    civ.append(static_cast<char>(CIV_CTRL));
    civ.append(static_cast<char>(CIV_CMD_RD_FREQ));
    civ.append(static_cast<char>(CIV_EOF));
    return civ;
}

QByteArray WfviewClient::civSetPtt(bool on) const
{
    QByteArray civ;
    civ.append(static_cast<char>(CIV_PRE));
    civ.append(static_cast<char>(CIV_PRE));
    civ.append(static_cast<char>(CIV_BCAST));
    civ.append(static_cast<char>(CIV_CTRL));
    civ.append(static_cast<char>(CIV_CMD_PTT));
    civ.append(static_cast<char>(0x00));
    civ.append(on ? static_cast<char>(0x01) : static_cast<char>(0x00));
    civ.append(static_cast<char>(CIV_EOF));
    return civ;
}

QByteArray WfviewClient::bcdEncode(quint64 hz) const
{
    // 5 BCD bytes, least significant byte first
    // Each byte: high nibble = tens digit, low nibble = units digit
    QByteArray result(5, '\x00');
    quint64 freq = hz;
    for (int i = 0; i < 5; ++i) {
        int lo = static_cast<int>(freq % 10); freq /= 10;
        int hi = static_cast<int>(freq % 10); freq /= 10;
        result[i] = static_cast<char>((hi << 4) | lo);
    }
    return result;
}

quint64 WfviewClient::bcdDecode(const QByteArray &b) const
{
    quint64 freq = 0;
    quint64 mult = 1;
    for (int i = 0; i < qMin(b.size(), 5); ++i) {
        auto byte = static_cast<uint8_t>(b[i]);
        freq += static_cast<quint64>(byte & 0x0F) * mult; mult *= 10;
        freq += static_cast<quint64>((byte >> 4) & 0x0F) * mult; mult *= 10;
    }
    return freq;
}
