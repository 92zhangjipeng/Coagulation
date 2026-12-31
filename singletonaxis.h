#ifndef SINGLETONAXIS_H
#define SINGLETONAXIS_H

#include <QtGlobal>
#include <QString>
#include <QPoint>
#include <QList>
#include <stdexcept>
#include <memory>
#include <mutex>

#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

typedef struct REAGENTZONEAXIS{
    quint8 index;
    QString reagname;
    QPoint Axispos;
}REAGENTZONEAXIS_;//试剂区坐标

typedef struct TESTCHNZONEAXIS {
    quint8 indexChn;
    quint8 offsetNeedle;
    QPoint axisPos;
}ChnAxis_; //通道坐标

typedef struct TRYTHECUPAXIS {
    quint8 numTube;
    quint8 offsetNeedle;
    quint8 indexTray;
    QPoint axisPos;
}TRYTHECUPAXIS_;//试杯区

typedef struct SAMPLEBLOODZONEAXISPOS {
    quint8 index;
    QPoint axisPos;
}SAMPLEBLOODZONEAXISPOS_;//血样区坐标


typedef struct EquipmentAXIS
{
    bool    bsycnFinished; //坐标同步状态
    QString equipmentType;
    QString AxixsSaveTime;
    QPoint  OriginAxis;
    quint8  euqipmentIndex;
    QPoint  cleanZoneoffsetRegNedl;
    QPoint  cleanZoneoffsetBlodNedl;
    QPoint  ThrowHoleAxis;
    QList<REAGENTZONEAXIS_* > reagentZoneAxispos;
    QList<ChnAxis_ *> pchnAxisPoint;
    QList<TRYTHECUPAXIS_ *> testTubeZoneAxisPos;
    QList<SAMPLEBLOODZONEAXISPOS_ *> bloodSampleAxisPos;

    // 构造函数
    EquipmentAXIS()
    {
        bsycnFinished = false;
        equipmentType = "";
        AxixsSaveTime = "";
        euqipmentIndex = 0;
        reagentZoneAxispos.clear();
        pchnAxisPoint.clear();
        testTubeZoneAxisPos.clear();
        bloodSampleAxisPos.clear();
    }
    // 析构函数 - 释放所有动态分配的内存
    ~EquipmentAXIS()
    {
        qDeleteAll(reagentZoneAxispos);
        qDeleteAll(pchnAxisPoint);
        qDeleteAll(testTubeZoneAxisPos);
        qDeleteAll(bloodSampleAxisPos);
    }

    // 拷贝构造函数
    EquipmentAXIS(const EquipmentAXIS& other)
    {
        bsycnFinished = other.bsycnFinished;
        equipmentType = other.equipmentType;
        AxixsSaveTime = other.AxixsSaveTime;
        OriginAxis = other.OriginAxis;
        euqipmentIndex = other.euqipmentIndex;
        cleanZoneoffsetRegNedl = other.cleanZoneoffsetRegNedl;
        cleanZoneoffsetBlodNedl = other.cleanZoneoffsetBlodNedl;
        ThrowHoleAxis = other.ThrowHoleAxis;

        // 深拷贝试剂区
        for (const auto& item : other.reagentZoneAxispos) {
            REAGENTZONEAXIS_* newItem = new REAGENTZONEAXIS_;
            *newItem = *item;
            reagentZoneAxispos.append(newItem);
        }

        // 深拷贝通道区
        for (const auto& item : other.pchnAxisPoint) {
            ChnAxis_* newItem = new ChnAxis_;
            *newItem = *item;
            pchnAxisPoint.append(newItem);
        }

        // 深拷贝试杯区
        for (const auto& item : other.testTubeZoneAxisPos) {
            TRYTHECUPAXIS_* newItem = new TRYTHECUPAXIS_;
            *newItem = *item;
            testTubeZoneAxisPos.append(newItem);
        }

        // 深拷贝血样区
        for (const auto& item : other.bloodSampleAxisPos) {
            SAMPLEBLOODZONEAXISPOS_* newItem = new SAMPLEBLOODZONEAXISPOS_;
            *newItem = *item;
            bloodSampleAxisPos.append(newItem);
        }
    }

    // 赋值运算符
    EquipmentAXIS& operator=(const EquipmentAXIS& other)
    {
        if (this != &other) {
            // 释放现有资源
            qDeleteAll(reagentZoneAxispos);
            qDeleteAll(pchnAxisPoint);
            qDeleteAll(testTubeZoneAxisPos);
            qDeleteAll(bloodSampleAxisPos);
            reagentZoneAxispos.clear();
            pchnAxisPoint.clear();
            testTubeZoneAxisPos.clear();
            bloodSampleAxisPos.clear();

            // 复制基本成员
            bsycnFinished = other.bsycnFinished;
            equipmentType = other.equipmentType;
            AxixsSaveTime = other.AxixsSaveTime;
            OriginAxis = other.OriginAxis;
            euqipmentIndex = other.euqipmentIndex;
            cleanZoneoffsetRegNedl = other.cleanZoneoffsetRegNedl;
            cleanZoneoffsetBlodNedl = other.cleanZoneoffsetBlodNedl;
            ThrowHoleAxis = other.ThrowHoleAxis;

            // 深拷贝试剂区
            for (const auto& item : other.reagentZoneAxispos) {
                REAGENTZONEAXIS_* newItem = new REAGENTZONEAXIS_;
                *newItem = *item;
                reagentZoneAxispos.append(newItem);
            }

            // 深拷贝通道区
            for (const auto& item : other.pchnAxisPoint) {
                ChnAxis_* newItem = new ChnAxis_;
                *newItem = *item;
                pchnAxisPoint.append(newItem);
            }

            // 深拷贝试杯区
            for (const auto& item : other.testTubeZoneAxisPos) {
                TRYTHECUPAXIS_* newItem = new TRYTHECUPAXIS_;
                *newItem = *item;
                testTubeZoneAxisPos.append(newItem);
            }

            // 深拷贝血样区
            for (const auto& item : other.bloodSampleAxisPos) {
                SAMPLEBLOODZONEAXISPOS_* newItem = new SAMPLEBLOODZONEAXISPOS_;
                *newItem = *item;
                bloodSampleAxisPos.append(newItem);
            }
        }
        return *this;
    }
}EquipmentAXIS_;






class SingletonAxis
{
public:
    static SingletonAxis *GetInstance();
    static EquipmentAXIS_ *GetpStruct();
    //static std::mutex mutex_;
    static void deleteInstance();
    static void sycnAxisState(bool bWrite, bool &sycnState);   //同步坐标标志
    static void equipmentKind(bool bWrite,QString &kindType);
    static void equipmentKind(bool bWrite,quint8 &kindType);
    static void paraAxisSaveTime(bool bWrite, QString &timesavestr);

    //保存、读取坐标
    static void originPos(const bool &bWrite, QPoint &pos);
    static void throwTubeHolePos(bool bWrite,QPoint &pos);
    static void cleanZoneAxisPos(bool bWrite,int indexNedl,QPoint &pos);
    static void reagetZoneAxisPos(bool bWrite,quint8 indexReag,QPoint &pos);
    static void chnZoneAxisPos(bool bWrite, quint8 numChn, quint8 offsetNeedle, QPoint& pos);
    static void bloodSampleZonePos(bool bWrite,quint8 numhole,QPoint &pos);


    //空试杯盘坐标
    static quint8 testTaryZoneAxisPos(bool bWrite,quint8 numhole,quint8 indexNeedle,QPoint &pos);
    static void   WriteEmptyTube_Coordinate(quint8 numhole,quint8 indexNeedle,QPoint emptypos);
    static quint8 witchoneindexTary(const quint8 indextube);

    //修改坐标
    static void operOriginAxis(bool bNotif_x,int posValue);
    static void oper_ThrowTubeHolePos(bool bNotif_x,int posValue);
    static void oper_CleanZonePos(bool bNotif_x,int indexNedl,int posValue);
    static void oper_ReagentZonePos(bool bNotif_x, quint8 indexReag, quint16 posValue);
    static void oper_TestChnZoneAxispos(bool isXAxis, quint8 numChn, quint8 offsetNedl , quint16 posValue);
    static void oper_bloodSampleZonePos(bool bNotif_x, quint8 numhole, quint16 posValue);
    static void oper_TestTrayZonaPos(bool bNotif_x, quint8 numhole, quint8 indexNeedle, quint16 posValue);
    //坐标映射空号
    static quint8 TeatTayr_findHole(int indexZ,QPoint moved);

    //把坐标写到坐标配置文件
    static bool exportToCoordinateText(const EquipmentAXIS_& equipment, const QString& filePath);

    static bool writeCoordinate(const QString &filePath);

    // 从文本文件导入设备坐标
	static void clearEquipmentData(EquipmentAXIS_& equipment);
    static bool importFromCoordinateText(const QString& filePath);
    static bool parseEquipmentInfoLine(const QString& line, EquipmentAXIS_& equipment);

    //根据试剂针移动的位置输出试剂索引
    static quint8 outPutLossReagentIndex(const QPoint &locpos);
    static bool   ismoveXYsuckReagent(const QPoint &locpos);

private:
    SingletonAxis();
    ~SingletonAxis();

    // 将其拷贝构造和赋值构造成为私有函数, 禁止外部拷贝和赋值
    SingletonAxis(const SingletonAxis &signalAxis);
    const SingletonAxis &operator =(const SingletonAxis &signalAxis);
private:
    static SingletonAxis  *g_pSingletonAxis;
    static EquipmentAXIS_ *g_pEquipAxiaspos;
    static std::mutex m_mutex;


};


#endif // SINGLETONAXIS_H
