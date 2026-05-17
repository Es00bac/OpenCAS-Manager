#pragma once

#include <QHash>
#include <QSet>
#include <QJsonObject>
#include <QStringList>
#include <QWidget>

class ApiClient;
struct ApiResponse;
class JsonViewWidget;
class MemoryAtlasView;
class MusubiRadarWidget;
class TomBeliefGraphWidget;
class SomaticGaugeWidget;
class CreativeLadderWidget;
class AffectiveHeatmapWidget;
class ConsolidationRiverWidget;
class SessionSwimLanesWidget;
class DaydreamSignalMapWidget;
class SystemHealthWidget;
class MemoryConstellation3D;
class FloatingWindow;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSplitter;
class QTabWidget;
class QTimer;
class QSpinBox;
class QTextEdit;
class QWidget;

class MemoryWindow : public QWidget {
    Q_OBJECT
public:
    explicit MemoryWindow(ApiClient *client, QWidget *parent = nullptr);

    bool hasAtlasViewForTest() const;
    int defaultNodeLimitForTest() const;
    int visualChartCountForTest() const;
    bool distributionsAreSecondaryForTest() const;
    int insightWidgetCountForTest() const;
    bool insightPanelsExposeConnectionStateForTest() const;
    bool insightPanelsHavePurposeTextForTest() const;
    QStringList insightEndpointPathsForTest() const;
    QStringList realtimeInsightRefreshPathsForTest() const;
    QString thoughtLineForTest(const QJsonObject &event, const QJsonObject &nodeMeta = {}) const;

private:
    QString landscapePath() const;
    QString retrievalPath() const;
    void loadLandscape();
    void loadMemoryActivity();
    void loadEpisodes();
    void inspectRetrieval();
    void loadNodeDetail(const QString &nodeId);
    void loadMusubi();
    void loadTomSummary();
    void loadSomatic();
    void loadCreativePromotions();
    void loadAffectiveTrends();
    void loadTelemetrySessions();
    void loadDaydreamSignals();
    void loadSystemHealth();
    void refreshInsights();
    QWidget *createInsightPanel(const QString &key, const QString &purpose, QWidget *visual, const QStringList &endpoints, QWidget *parent);
    void recordInsightSource(const QString &key, const QString &endpoint, const ApiResponse &response, const QString &summary, bool empty = false);
    void openAtlasPopout();
    void openConstellationPopout();
    void setAtlasExpanded(bool expanded);
    void renderStats(const QJsonObject &stats);
    void renderSelectedNode(const QJsonObject &node);
    void renderThoughtFlow(const QJsonObject &activity);
    QString thoughtLineForEvent(const QJsonObject &event, const QJsonObject &nodeMeta) const;
    void appendThoughtLine(const QString &htmlLine);
    void setStatus(const QString &status);

    ApiClient *client_ = nullptr;
    MemoryAtlasView *atlas_ = nullptr;
    QPushButton *expandAtlas_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *stats_ = nullptr;
    QLineEdit *query_ = nullptr;
    QLineEdit *session_ = nullptr;
    QLineEdit *retrievalQuery_ = nullptr;
    QComboBox *kind_ = nullptr;
    QComboBox *emotion_ = nullptr;
    QComboBox *method_ = nullptr;
    QComboBox *layoutMode_ = nullptr;
    QComboBox *colorBy_ = nullptr;
    QSpinBox *limit_ = nullptr;
    QSpinBox *ageDays_ = nullptr;
    QSpinBox *retrievalLimit_ = nullptr;
    QDoubleSpinBox *edgeConfidence_ = nullptr;
    QDoubleSpinBox *retrievalConfidence_ = nullptr;
    QCheckBox *includeMemories_ = nullptr;
    QCheckBox *includeProposals_ = nullptr;
    QCheckBox *showEdges_ = nullptr;
    QCheckBox *showThoughtFlow_ = nullptr;
    QCheckBox *autoRefresh_ = nullptr;
    QSplitter *mainSplitter_ = nullptr;
    QWidget *controlsPane_ = nullptr;
    QSplitter *rightContent_ = nullptr;
    QWidget *visualPanel_ = nullptr;
    QTabWidget *detailTabs_ = nullptr;
    QTabWidget *vizTabs_ = nullptr;
    QTextEdit *selection_ = nullptr;
    QWidget *thoughtFlowPanel_ = nullptr;
    QTextEdit *thoughtFlow_ = nullptr;
    QLabel *distributionSummary_ = nullptr;
    JsonViewWidget *rawLandscape_ = nullptr;
    JsonViewWidget *nodeDetail_ = nullptr;
    JsonViewWidget *timeline_ = nullptr;
    JsonViewWidget *retrieval_ = nullptr;
    MusubiRadarWidget *musubiRadar_ = nullptr;
    TomBeliefGraphWidget *tomBeliefGraph_ = nullptr;
    SomaticGaugeWidget *somaticGauge_ = nullptr;
    CreativeLadderWidget *creativeLadder_ = nullptr;
    AffectiveHeatmapWidget *affectiveHeatmap_ = nullptr;
    ConsolidationRiverWidget *consolidationRiver_ = nullptr;
    SessionSwimLanesWidget *sessionSwimLanes_ = nullptr;
    DaydreamSignalMapWidget *daydreamSignalMap_ = nullptr;
    SystemHealthWidget *systemHealth_ = nullptr;
    struct InsightPanel {
        QLabel *purpose = nullptr;
        QLabel *status = nullptr;
        QStringList endpoints;
        QHash<QString, QString> sourceStates;
        QHash<QString, QString> sourceLevels;
    };
    QHash<QString, InsightPanel> insightPanels_;
    QStringList realtimeInsightPaths_;
    MemoryConstellation3D *constellation3D_ = nullptr;
    FloatingWindow *atlasFlowWindow_ = nullptr;
    MemoryAtlasView *atlasPopout_ = nullptr;
    QTextEdit *thoughtFlowPopout_ = nullptr;
    FloatingWindow *constellationFlowWindow_ = nullptr;
    MemoryConstellation3D *constellation3DPopout_ = nullptr;
    QTimer *refreshTimer_ = nullptr;
    QTimer *insightRefreshTimer_ = nullptr;
    QTimer *activityTimer_ = nullptr;
    QJsonObject latestActivity_;
    QJsonObject latestLandscape_;
    bool activityRequestInFlight_ = false;
    int activityFailureStreak_ = 0;
    bool atlasRequestInFlight_ = false;
    bool pendingAtlasRefresh_ = false;
    bool atlasExpanded_ = false;
    QSet<QString> seenFlowEventIds_;
};
