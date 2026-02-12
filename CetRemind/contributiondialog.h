#ifndef CONTRIBUTIONDIALOG_H
#define CONTRIBUTIONDIALOG_H

#include <QDialog>
#include <QDateTime>
#include <QMessageBox>
#include <QUrl>
#include <QMultiMap>
#include <QSettings>

namespace Ui {
class ContributionDialog;
}

class QNetworkAccessManager;
class QNetworkReply;

class ContributionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ContributionDialog(QWidget *parent = nullptr);
    ~ContributionDialog();

    void getUserInfo(QString &username, QString &password);
    void setUserInfo(const QString &username, const QString &password);

private slots:
    void on_calculateButton_clicked();
    void doReplyFinished(QNetworkReply *reply);

    void on_baseLineEdit_textChanged(const QString &arg1);

    void on_exportButton_clicked();

private:
    void startRequest(const QString &method, const QString &url, 
        const QString &contentType = QString(), const QByteArray &data = QByteArray(), 
        const QByteArray &cookie = QByteArray());
    QDateTime date2QDateTime(const QString &date);
    void getWorkOvertimeDetailList(void);
    void getMonthSignInfo(void);
    void passportLoginAuth(void);
    bool parseWorkOvertimeDetailListJSON(const QString &data);
    bool parseMonthSignInfoJSON(const QString &data);

private:
    Ui::ContributionDialog *ui;
    QSettings *const m_settings;
    QNetworkAccessManager *const m_manager;
    QByteArray m_cookie;
    QUrl m_redirection;
    int m_holidayType;      // 假期类型
    int m_contributionBase; // 基数
    QMessageBox m_tipBox;
    QMap<QString, double> m_dayHours; // 每天工作的小时数
    QMap<QString, QString> m_dayRecords; // 每天工作的打开记录
    struct contributionInfo {
        QString timeValue;
        double realHours;
        QString overTimeTypeName;
        int status;
    };
    QMultiMap<QString, contributionInfo> m_contrInfo; // 贡献的信息
};

#endif // CONTRIBUTIONDIALOG_H
