#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include "singletonaxis.h"
#include "cglobal.h"
#include "QsLog/include/QsLog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStringList>
#include <QTextStream>
#include <algorithm>
#include <exception>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string>

SingletonAxis *SingletonAxis::g_pSingletonAxis = new (std::nothrow) SingletonAxis;
EquipmentAXIS_ *SingletonAxis::g_pEquipAxiaspos = NULL;
std::mutex SingletonAxis::m_mutex;


SingletonAxis *SingletonAxis::GetInstance()
{
    return g_pSingletonAxis;
}



EquipmentAXIS_ *SingletonAxis::GetpStruct()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (g_pEquipAxiaspos == nullptr)
    {
        g_pEquipAxiaspos = new (std::nothrow) EquipmentAXIS_;
        if (!g_pEquipAxiaspos) {
            QLOG_ERROR() << "Failed to allocate memory for EquipmentAXIS";
        } else {
            QLOG_DEBUG() << "坐标结构体已分配(GetpStruct)";
        }
    }
    return g_pEquipAxiaspos;
}



void SingletonAxis::deleteInstance()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    QLOG_DEBUG() << "释放坐标单例";
    if(g_pSingletonAxis){
        delete g_pSingletonAxis;
        g_pSingletonAxis = NULL;
    }

    if (g_pEquipAxiaspos) {
        delete g_pEquipAxiaspos;
        g_pEquipAxiaspos = NULL;
    }
}


void SingletonAxis::sycnAxisState(bool bWrite, bool &sycnState)
{
    if (auto axisData = GetpStruct()) {
        bWrite ? axisData->bsycnFinished = sycnState : sycnState = axisData->bsycnFinished;
    }
}

void SingletonAxis::equipmentKind(bool bWrite,QString &kindType)
{
    if (auto axisData = GetpStruct()) {
        bWrite ? axisData->equipmentType = kindType : kindType = axisData->equipmentType;
    }
}


void SingletonAxis::equipmentKind(bool bWrite, quint8 &kindType)
{
    if (auto axisData = GetpStruct()) {
        bWrite ? axisData->euqipmentIndex = kindType : kindType = axisData->euqipmentIndex;
    }
}


void SingletonAxis::paraAxisSaveTime(bool bWrite,QString &timesavestr)
{
    if (auto axisData = GetpStruct()) {
        bWrite ? axisData->AxixsSaveTime = timesavestr : timesavestr = axisData->AxixsSaveTime;
    }
}


void SingletonAxis::originPos(const bool &bWrite, QPoint &pos)
{
    if (auto axisData = GetpStruct()) {
        bWrite ? axisData->OriginAxis = pos : pos = axisData->OriginAxis;
    }
}


void SingletonAxis::throwTubeHolePos(bool bWrite, QPoint &pos)
{
    if (auto axisData = GetpStruct()) {
        bWrite ? axisData->ThrowHoleAxis = pos : pos = axisData->ThrowHoleAxis;
        QLOG_DEBUG() << "弃杯孔坐标:" << axisData->ThrowHoleAxis << __FUNCTION__ << __LINE__;
    }
}

void SingletonAxis::cleanZoneAxisPos(bool bWrite,int indexNedl,QPoint &pos)
{
    EquipmentAXIS_* axisData = GetpStruct();
    if (!axisData) {
        return;
    }

    // 获取目标指针的lambda
    auto getTargetPoint = [&]() -> QPoint* {
        switch (indexNedl) {
        case MOTOR_BLOOD_INDEX:
            return &axisData->cleanZoneoffsetBlodNedl;
        case MOTOR_REAGNET_INDEX:
            return &axisData->cleanZoneoffsetRegNedl;
        default:
            QLOG_WARN() << "Invalid needle index:" << indexNedl;
            return nullptr;
        }
    };

    QPoint* targetPoint = getTargetPoint();
    if (!targetPoint) {
        return;
    }

    if (bWrite) {
        *targetPoint = pos;
    } else {
        pos = *targetPoint;
    }
}

bool SingletonAxis::ismoveXYsuckReagent(const QPoint &locpos){
    if (!g_pEquipAxiaspos) {
        return false;
    }
    auto &container = g_pEquipAxiaspos->reagentZoneAxispos;
    auto findIt = std::find_if(container.cbegin(), container.cend(),
            [&locpos](const REAGENTZONEAXIS_ *item) {
                if (!item) {
                    QLOG_ERROR() << "findReagentIndex: null item in reagent position container";
                    return false;
                }
                return item->Axispos == locpos;
            });
    if(findIt == container.cend()){
        return false;
    }
    return true;
}


quint8 SingletonAxis::outPutLossReagentIndex(const QPoint &locpos)
{
    if (!g_pEquipAxiaspos) {
        QLOG_ERROR() << "Equipment axis data not initialized";
        return 255;
    }

    auto &container = g_pEquipAxiaspos->reagentZoneAxispos;
    auto findIt = std::find_if(container.cbegin(), container.cend(),
            [&locpos](const REAGENTZONEAXIS_ *item) {
                if (!item) {
                    QLOG_ERROR() << "findReagentIndex: null item in reagent position container";
                    return false;
                }
                return item->Axispos == locpos;
            });
    if(findIt == container.cend()){
        QLOG_ERROR() << "试剂针移动影射试剂索引无效(非试剂区坐标)" ;
        return 255;
    }
	return (*findIt)->index;
}

void SingletonAxis::reagetZoneAxisPos(bool bWrite, quint8 indexReag, QPoint &pos)
{
    if (!g_pEquipAxiaspos) {
        QLOG_ERROR() << "Equipment axis data not initialized";
        pos = QPoint(0, 0);
        return;
    }

    auto &container = g_pEquipAxiaspos->reagentZoneAxispos;

    auto findIt = std::find_if(container.begin(), container.end(),
            [indexReag](const REAGENTZONEAXIS_ *item) {
                return item && item->index == indexReag;
            });

    if (bWrite) {
        if (findIt != container.end()) {
            (*findIt)->Axispos = pos;
            (*findIt)->reagname.clear();
        } else {
            auto newItem = std::make_unique<REAGENTZONEAXIS_>();
            newItem->index = indexReag;
            newItem->Axispos = pos;
            newItem->reagname.clear();
            container.append(newItem.release());
        }
    } else {
        if (findIt != container.end()) {
            pos = (*findIt)->Axispos;
        } else {
            QLOG_WARN() << "Reagent zone not found for index:" << indexReag;
            pos = QPoint(0, 0);
        }
    }
	return;
}

void SingletonAxis::chnZoneAxisPos(bool bWrite, quint8 numChn, quint8 offsetNeedle , QPoint &pos)
{
    auto axisData = GetpStruct();
    if (!axisData) {
        pos = QPoint(0, 0);
        return;
    }

    auto& axisPoints = axisData->pchnAxisPoint;

    // 使用std::find_if查找，更简洁
    auto it = std::find_if(axisPoints.begin(), axisPoints.end(),
        [numChn, offsetNeedle](const ChnAxis_* item) {
            return item && item->indexChn == numChn && item->offsetNeedle == offsetNeedle;
        });

    if (bWrite) {
       if (it != axisPoints.end()) {
           // 更新已存在的项
           (*it)->axisPos = pos;
       } else {
           // 创建新项
           auto* newItem = new ChnAxis_{numChn, offsetNeedle, pos};  // 使用初始化列表
           axisPoints.push_back(newItem);
       }
   } else {
       // 读取模式
       if (it != axisPoints.end()) {
           pos = (*it)->axisPos;
       } else {
           QLOG_WARN() << "Channel zone not found for channel:" << numChn
                      << "offset:" << offsetNeedle;
           pos = QPoint(0, 0);
       }
   }
}

void SingletonAxis::bloodSampleZonePos(bool bWrite,quint8 numhole,QPoint &pos)
{
    auto axisData = GetpStruct();
    if (!axisData) {
        pos = QPoint(0, 0);
        return;
    }

    auto& bloodSampleList = axisData->bloodSampleAxisPos;
    auto it = std::find_if(bloodSampleList.begin(), bloodSampleList.end(),
        [numhole](SAMPLEBLOODZONEAXISPOS_* item) {
            return item != nullptr && item->index == numhole;
        });

    if (bWrite) {
        if (it != bloodSampleList.end()) {
            (*it)->axisPos = pos;
        } else {
            SAMPLEBLOODZONEAXISPOS_* newItem = new SAMPLEBLOODZONEAXISPOS_;
            newItem->index = numhole;
            newItem->axisPos = pos;
            bloodSampleList.append(newItem);
        }
    } else if (it != bloodSampleList.end()) {
        pos = (*it)->axisPos;
    } else {
        QLOG_WARN() << "Blood sample zone not found for index:" << numhole;
        pos = QPoint(0, 0);
    }
}

//写试管区坐标
void SingletonAxis::WriteEmptyTube_Coordinate(quint8 numhole,quint8 indexNeedle,QPoint emptypos)
{
    auto& tubeList = GetpStruct()->testTubeZoneAxisPos;

    auto it = std::find_if(tubeList.begin(),tubeList.end(),
        [numhole, indexNeedle](TRYTHECUPAXIS_* item) {
            return item != nullptr &&
                   item->numTube == numhole &&
                   item->offsetNeedle == indexNeedle;
    });
    if (it != tubeList.end()) {
        // 已存在，更新位置
        (*it)->axisPos = emptypos;
    } else {
        // 不存在，创建新记录
        TRYTHECUPAXIS_* newItem = new TRYTHECUPAXIS_;
        newItem->axisPos = emptypos;
        newItem->offsetNeedle = indexNeedle;
        newItem->numTube = numhole;
        newItem->indexTray = witchoneindexTary(numhole);
        tubeList.push_back(newItem);
    }
    return;
}

//试杯孔在哪个盘
quint8 SingletonAxis::witchoneindexTary(const quint8 indextube)
{
    return indextube >= 240 ? 0 : (indextube / 60) + 1;
}


quint8 SingletonAxis::testTaryZoneAxisPos(bool bWrite,quint8 numhole,quint8 indexNeedle,QPoint &pos)
{
    auto axisData = GetpStruct();
    if (!axisData) {
        pos = QPoint(0, 0);
        return 0;
    }

    if (bWrite) {
        WriteEmptyTube_Coordinate(numhole, indexNeedle, pos);
        return witchoneindexTary(numhole);
    }

    auto& tubeList = axisData->testTubeZoneAxisPos;
    auto it = std::find_if(tubeList.constBegin(), tubeList.constEnd(),
            [=](TRYTHECUPAXIS_* item) {
                return item && item->offsetNeedle == indexNeedle && item->numTube == numhole;
            });

    if (it != tubeList.constEnd()) {
        pos = (*it)->axisPos;
        return (*it)->indexTray;
    }

    QLOG_WARN() << "Test tube zone not found for tube:" << numhole << "needle:" << indexNeedle;
    pos = QPoint(0, 0);
    return 0;
}



//修改坐标
void SingletonAxis::operOriginAxis(bool bNotif_x,int posValue)
{
    auto axisData = GetpStruct();
    if (!axisData) return;

    bNotif_x ? axisData->OriginAxis.setX(posValue) : axisData->OriginAxis.setY(posValue);
}

void SingletonAxis::oper_ThrowTubeHolePos(bool bNotif_x,int posValue)
{
    auto axisData = GetpStruct();
    if (!axisData) return;

    bNotif_x ? axisData->ThrowHoleAxis.setX(posValue) : axisData->ThrowHoleAxis.setY(posValue);
}

void SingletonAxis::oper_CleanZonePos(bool bNotif_x,int indexNedl,int posValue)
{
	auto axisData = GetpStruct();
	if (!axisData) return;

	QPoint* targetPoint = nullptr;

	switch (indexNedl) {
	case MOTOR_BLOOD_INDEX:
		targetPoint = &axisData->cleanZoneoffsetBlodNedl;
		break;
	case MOTOR_REAGNET_INDEX:
		targetPoint = &axisData->cleanZoneoffsetRegNedl;
		break;
	default:
		return;
	}

	if (bNotif_x) {
		targetPoint->setX(posValue);
	}
	else {
		targetPoint->setY(posValue);
	} 
}


// 修改试剂区位置
void SingletonAxis::oper_ReagentZonePos(bool bNotif_x,quint8 indexReag,quint16 posValue)
{
    auto axisData = GetpStruct();
    if (!axisData) return;

    auto& reagentList = axisData->reagentZoneAxispos;

    // 查找现有试剂
    auto it = std::find_if(reagentList.begin(), reagentList.end(),
        [indexReag](REAGENTZONEAXIS_* item) {
            return item != nullptr && item->index == indexReag;
    });

    if (it != reagentList.end()) {
        bNotif_x ? (*it)->Axispos.setX(posValue) : (*it)->Axispos.setY(posValue);
    } else {
        // 创建新试剂项
        REAGENTZONEAXIS_* newReagent = new REAGENTZONEAXIS_;
        newReagent->index = indexReag;
        newReagent->reagname = "";
        bNotif_x ? newReagent->Axispos.setX(posValue) : newReagent->Axispos.setY(posValue);
        reagentList.push_back(newReagent);
    }
}




void SingletonAxis::oper_TestChnZoneAxispos(bool isXAxis, quint8 numChn, quint8 offsetNedl, quint16 posValue)
{
    if (!g_pEquipAxiaspos) {
        QLOG_ERROR() << "Equipment axis data not initialized";
        return;
    }

    auto& points = g_pEquipAxiaspos->pchnAxisPoint;

    auto it = std::find_if(points.begin(), points.end(),
            [numChn, offsetNedl](const ChnAxis_* entry) {
                return entry && entry->indexChn == numChn && entry->offsetNeedle == offsetNedl;
            });

   if (it != points.end()) {
            isXAxis ? (*it)->axisPos.setX(posValue) : (*it)->axisPos.setY(posValue);
    } 
   else 
   {
        auto* newEntry = new ChnAxis_{ numChn, offsetNedl, QPoint(isXAxis ? posValue : 0, isXAxis ? 0 : posValue)
        };
        points.push_back(newEntry);
    }
    return;
}


void SingletonAxis::oper_bloodSampleZonePos(bool bNotif_x,quint8 numhole,quint16 posValue)
{
    auto axisData = GetpStruct();
    if (!axisData) return;

    auto& bloodSampleList = axisData->bloodSampleAxisPos;

    // 查找现有记录
    auto it = std::find_if(bloodSampleList.begin(), bloodSampleList.end(),
        [numhole](SAMPLEBLOODZONEAXISPOS_* item) {
            return item != nullptr && item->index == numhole;
        });

    if (it != bloodSampleList.end()) {
        // 更新现有记录
        if (bNotif_x) {
            (*it)->axisPos.setX(posValue);
        } else {
            (*it)->axisPos.setY(posValue);
        }
    } else {
        // 创建新记录
        SAMPLEBLOODZONEAXISPOS_* newItem = new SAMPLEBLOODZONEAXISPOS_;
        newItem->index = numhole;
        if (bNotif_x) {
            newItem->axisPos.setX(posValue);
        } else {
            newItem->axisPos.setY(posValue);
        }
        bloodSampleList.push_back(newItem);
    }
}

void SingletonAxis::oper_TestTrayZonaPos(bool bNotif_x,quint8 numhole,quint8 indexNeedle,quint16 posValue)
{
    auto axisData = GetpStruct();
    if (!axisData) return;

    auto& tubeList = axisData->testTubeZoneAxisPos;

    // 查找现有记录
    auto it = std::find_if(tubeList.begin(), tubeList.end(),
        [numhole, indexNeedle](TRYTHECUPAXIS_* item) {
            return item != nullptr &&
                   item->numTube == numhole &&
                   item->offsetNeedle == indexNeedle;
        });

    if (it != tubeList.end()) {
        // 更新现有记录
        if (bNotif_x) {
            (*it)->axisPos.setX(posValue);
        } else {
            (*it)->axisPos.setY(posValue);
        }
    } else {
        // 创建新记录
        TRYTHECUPAXIS_* newItem = new TRYTHECUPAXIS_;
        newItem->numTube = numhole;
        newItem->offsetNeedle = indexNeedle;
        newItem->indexTray = witchoneindexTary(numhole);
        if (bNotif_x) {
            newItem->axisPos.setX(posValue);
        } else {
            newItem->axisPos.setY(posValue);
        }
        tubeList.push_back(newItem);
    }
}



quint8 SingletonAxis::TeatTayr_findHole(int indexZ,QPoint moved)
{
    QLOG_DEBUG() << "映射找试管盘坐标" << moved << "offset针" << indexZ;

    auto axisData = GetpStruct();
    if (!axisData) return 250;

    auto& tubeList = axisData->testTubeZoneAxisPos;

    // 使用std::find_if查找匹配的元素
    auto it = std::find_if(tubeList.begin(), tubeList.end(),
        [indexZ, moved](TRYTHECUPAXIS_* item) {
            return item != nullptr &&
                   item->offsetNeedle == indexZ &&
                   item->axisPos == moved;
        });

    return (it != tubeList.end()) ? (*it)->numTube : 250;
}


SingletonAxis::SingletonAxis()
{
    if (!g_pEquipAxiaspos){
        g_pEquipAxiaspos = new EquipmentAXIS_;
        QLOG_DEBUG() << "坐标结构体分配内存";

        // 确保容器初始化为空
        g_pEquipAxiaspos->reagentZoneAxispos.clear();
        g_pEquipAxiaspos->bloodSampleAxisPos.clear();
        g_pEquipAxiaspos->testTubeZoneAxisPos.clear();
        g_pEquipAxiaspos->pchnAxisPoint.clear();
    }
}

SingletonAxis::~SingletonAxis()
{
    if (g_pEquipAxiaspos) {
        // 使用lambda函数进行安全清理
        auto safeDeleteContainer = [](auto& container) {
            for (auto item : container) {
                if (item) {
                    delete item;
                }
            }
            container.clear();
        };

        safeDeleteContainer(g_pEquipAxiaspos->reagentZoneAxispos);
        safeDeleteContainer(g_pEquipAxiaspos->bloodSampleAxisPos);
        safeDeleteContainer(g_pEquipAxiaspos->testTubeZoneAxisPos);
        safeDeleteContainer(g_pEquipAxiaspos->pchnAxisPoint);

        delete g_pEquipAxiaspos;
        g_pEquipAxiaspos = nullptr;
    }
}

bool SingletonAxis::writeCoordinate(const QString &filePath)
{
    return exportToCoordinateText(*g_pEquipAxiaspos,filePath);
}

bool SingletonAxis::exportToCoordinateText(const EquipmentAXIS_& equipment, const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QLOG_ERROR() << "无法打开文件"<<filePath;
        return false;
    }

    QTextStream out(&file);
    out.setCodec("UTF-8");

    out << "# Equipment Configuration\n";
    out << "# Generated: " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
    out << "# Equipment Type: " << equipment.equipmentType << "\n";
    out << "# Sync Status: " << (equipment.bsycnFinished ? "Completed" : "Pending") << "\n";
    out << "# Origin Axis: " << equipment.OriginAxis.x() << "," << equipment.OriginAxis.y() << "\n";
    out << "# Equipment Index: " << equipment.euqipmentIndex << "\n";
    out << "# Clean Zone (Reagent): " << equipment.cleanZoneoffsetRegNedl.x() << "," << equipment.cleanZoneoffsetRegNedl.y() << "\n";
    out << "# Clean Zone (Blood): " << equipment.cleanZoneoffsetBlodNedl.x() << "," << equipment.cleanZoneoffsetBlodNedl.y() << "\n";
    out << "# Throw Hole Axis: " << equipment.ThrowHoleAxis.x() << "," << equipment.ThrowHoleAxis.y() << "\n\n";

    // 输出试剂区坐标
    out << "# Reagent Zone Coordinates\n";
    out << "# Index,ReagentName,X,Y\n";
    for (const auto& reagent : equipment.reagentZoneAxispos) {
        out << reagent->index << ","
            << "\"" << reagent->reagname << "\","
            << reagent->Axispos.x() << ","
            << reagent->Axispos.y() << "\n";
    }
    out << "\n";

    // 输出通道区坐标
    out << "# Channel Coordinates\n";
    out << "# Index,Offset,X,Y\n";
    for (const auto& channel : equipment.pchnAxisPoint) {
        out << channel->indexChn << ","
            << channel->offsetNeedle << ","
            << channel->axisPos.x() << ","
            << channel->axisPos.y() << "\n";
    }
    out << "\n";

    // 输出试杯区坐标
    out << "# Test Tube Zone Coordinates\n";
    out << "# TubeNum,Offset,TrayIndex,X,Y\n";
    for (const auto& tube : equipment.testTubeZoneAxisPos) {
        out << tube->numTube << ","
            << tube->offsetNeedle << ","
            << tube->indexTray << ","
            << tube->axisPos.x() << ","
            << tube->axisPos.y() << "\n";
    }
    out << "\n";

    // 输出血样区坐标
    out << "# Blood Sample Zone Coordinates\n";
    out << "# Index,X,Y\n";
    for (const auto& blood : equipment.bloodSampleAxisPos) {
        out << blood->index << ","
            << blood->axisPos.x() << ","
            << blood->axisPos.y() << "\n";
    }

    file.close();
    return true;
}

// 从文本文件导入设备坐标
QStringList parseCSVLine(const QString& line)
{
	QStringList result;
	QString currentField;
	bool inQuotes = false;
	bool wasInQuotes = false;

	for (int i = 0; i < line.length(); ++i) {
		QChar c = line[i];

		if (c == '\"') {
			if (inQuotes && i + 1 < line.length() && line[i + 1] == '\"') {
				// 转义引号
				currentField += '\"';
				i++; // 跳过下一个引号
			}
			else {
				inQuotes = !inQuotes;
				wasInQuotes = true;
			}
		}
		else if (c == ',' && !inQuotes) {
			result.append(currentField);
			currentField.clear();
			wasInQuotes = false;
		}
		else {
			currentField += c;
		}
	}

	result.append(currentField);

	// 去除字段两端的引号（如果原本有的话）
	for (int i = 0; i < result.size(); ++i) {
		if (result[i].startsWith('\"') && result[i].endsWith('\"')) {
			result[i] = result[i].mid(1, result[i].length() - 2);
		}
	}

	return result;
}

void updateCurrentSection(const QString& line, QString& currentSection)
{
    if (line.contains("Reagent Zone Coordinates", Qt::CaseInsensitive)) {
            currentSection = "Reagent";
    } else if (line.contains("Channel Coordinates", Qt::CaseInsensitive)) {
        currentSection = "Channel";
    } else if (line.contains("Test Tube Zone Coordinates", Qt::CaseInsensitive)) {
        currentSection = "TestTube";
    } else if (line.contains("Blood Sample Zone Coordinates", Qt::CaseInsensitive)) {
        currentSection = "Blood";
    } else if (line.contains("Equipment Configuration", Qt::CaseInsensitive)) {
        currentSection = "Header";
    }
}

REAGENTZONEAXIS_* parseReagentLine(const QString& line, int lineNumber)
{
    QStringList fields = parseCSVLine(line);
    if (fields.size() < 4) {
        throw std::runtime_error(QString("Reagent zone data format error at line %1").arg(lineNumber).toStdString());
    }

    REAGENTZONEAXIS_* reagent = new REAGENTZONEAXIS_();

    bool indexOk = false;
    reagent->index = static_cast<quint8>(fields[0].toUInt(&indexOk));
    if (!indexOk) {
        delete reagent;
        throw std::runtime_error(QString("Invalid reagent index at line %1").arg(lineNumber).toStdString());
    }

    reagent->reagname = fields[1].replace("\"\"", "\"");

    bool xOk = false, yOk = false;
    reagent->Axispos.setX(fields[2].toInt(&xOk));
    reagent->Axispos.setY(fields[3].toInt(&yOk));
    if (!xOk || !yOk) {
        delete reagent;
        throw std::runtime_error(QString("Invalid coordinate values at line %1").arg(lineNumber).toStdString());
    }

    return reagent;
}

ChnAxis_* parseChannelLine(const QString& line, int lineNumber)
{
    QStringList fields = parseCSVLine(line);
    if (fields.size() < 4) {
        throw std::runtime_error(QString("Channel data format error at line %1").arg(lineNumber).toStdString());
    }

    ChnAxis_* channel = new ChnAxis_();
    bool indexOk = false, offsetOk = false;
    channel->indexChn = static_cast<quint8>(fields[0].toUInt(&indexOk));
    channel->offsetNeedle = static_cast<quint8>(fields[1].toUInt(&offsetOk));

    if (!indexOk || !offsetOk) {
        delete channel;
        throw std::runtime_error(QString("Invalid channel data at line %1").arg(lineNumber).toStdString());
    }

    bool xOk = false, yOk = false;
    channel->axisPos.setX(fields[2].toInt(&xOk));
    channel->axisPos.setY(fields[3].toInt(&yOk));
    if (!xOk || !yOk) {
        delete channel;
        throw std::runtime_error(QString("Invalid coordinate values at line %1").arg(lineNumber).toStdString());
    }

    return channel;
}

TRYTHECUPAXIS_* parseTestTubeLine(const QString& line, int lineNumber)
{
    QStringList fields = parseCSVLine(line);
    if (fields.size() < 5) {
        throw std::runtime_error(QString("Test tube zone data format error at line %1").arg(lineNumber).toStdString());
    }

    TRYTHECUPAXIS_* tube = new TRYTHECUPAXIS_();

    bool numTubeOk = false, offsetOk = false, trayOk = false;
    tube->numTube = static_cast<quint8>(fields[0].toUInt(&numTubeOk));
    tube->offsetNeedle = static_cast<quint8>(fields[1].toUInt(&offsetOk));
    tube->indexTray = static_cast<quint8>(fields[2].toUInt(&trayOk));

    if (!numTubeOk || !offsetOk || !trayOk) {
        delete tube;
        throw std::runtime_error(QString("Invalid test tube data at line %1").arg(lineNumber).toStdString());
    }

    bool xOk = false, yOk = false;
    tube->axisPos.setX(fields[3].toInt(&xOk));
    tube->axisPos.setY(fields[4].toInt(&yOk));
    if (!xOk || !yOk) {
        delete tube;
        throw std::runtime_error(QString("Invalid coordinate values at line %1").arg(lineNumber).toStdString());
    }

    return tube;
}



SAMPLEBLOODZONEAXISPOS_* parseBloodLine(const QString& line, int lineNumber)
{
    QStringList fields = parseCSVLine(line);
    if (fields.size() < 3) {
        throw std::runtime_error(QString("Blood sample zone data format error at line %1").arg(lineNumber).toStdString());
    }

    SAMPLEBLOODZONEAXISPOS_* blood = new SAMPLEBLOODZONEAXISPOS_();

    bool indexOk = false;
    blood->index = static_cast<quint8>(fields[0].toUInt(&indexOk));
    if (!indexOk) {
        delete blood;
        throw std::runtime_error(QString("Invalid blood sample index at line %1").arg(lineNumber).toStdString());
    }

    bool xOk = false, yOk = false;
    blood->axisPos.setX(fields[1].toInt(&xOk));
    blood->axisPos.setY(fields[2].toInt(&yOk));
    if (!xOk || !yOk) {
        delete blood;
        throw std::runtime_error(QString("Invalid coordinate values at line %1").arg(lineNumber).toStdString());
    }

    return blood;
}

bool SingletonAxis::parseEquipmentInfoLine(const QString& line, EquipmentAXIS_& equipment)
{
    QString trimmedLine = line.trimmed();

    if (trimmedLine.startsWith("# Equipment Type:")) {
        equipment.equipmentType = trimmedLine.section(':', 1).trimmed();
        return true;
    }
    else if (trimmedLine.startsWith("# Origin Axis:")) {
        QString coordStr = trimmedLine.section(':', 1).trimmed();
        QStringList coords = coordStr.split(',');
        if (coords.size() == 2) {
            bool okX, okY;
            int x = coords[0].trimmed().toInt(&okX);
            int y = coords[1].trimmed().toInt(&okY);
            if (okX && okY) {
                equipment.OriginAxis.setX(x);
                equipment.OriginAxis.setY(y);
                return true;
            }
        }
    }
    else if (trimmedLine.startsWith("# Clean Zone (Reagent):")) {
        QString coordStr = trimmedLine.section(':', 1).trimmed();
        QStringList coords = coordStr.split(',');
        if (coords.size() == 2) {
            bool okX, okY;
            int x = coords[0].trimmed().toInt(&okX);
            int y = coords[1].trimmed().toInt(&okY);
            if (okX && okY) {
                equipment.cleanZoneoffsetRegNedl.setX(x);
                equipment.cleanZoneoffsetRegNedl.setY(y);
                return true;
            }
        }
    }
    else if (trimmedLine.startsWith("# Clean Zone (Blood):")) {
        QString coordStr = trimmedLine.section(':', 1).trimmed();
        QStringList coords = coordStr.split(',');
        if (coords.size() == 2) {
            bool okX, okY;
            int x = coords[0].trimmed().toInt(&okX);
            int y = coords[1].trimmed().toInt(&okY);
            if (okX && okY) {
                equipment.cleanZoneoffsetBlodNedl.setX(x);
                equipment.cleanZoneoffsetBlodNedl.setY(y);
                return true;
            }
        }
    }
    else if (trimmedLine.startsWith("# Throw Hole Axis:")) {
        QString coordStr = trimmedLine.section(':', 1).trimmed();
        QStringList coords = coordStr.split(',');
        if (coords.size() == 2) {
            bool okX, okY;
            int x = coords[0].trimmed().toInt(&okX);
            int y = coords[1].trimmed().toInt(&okY);
            if (okX && okY) {
                equipment.ThrowHoleAxis.setX(x);
                equipment.ThrowHoleAxis.setY(y);
                return true;
            }
        }
    }
    else if (trimmedLine.startsWith("# Equipment Index:")) {
        bool ok;
        int index = trimmedLine.section(':', 1).trimmed().toInt(&ok);
        if (ok) {
            equipment.euqipmentIndex = index;
            return true;
        }
    }
    else if (trimmedLine.startsWith("# Sync Status:")) {
		equipment.bsycnFinished = ("Completed" == trimmedLine.section(':', 1).trimmed()) ? true : false;
        return true;
    }
    else if (trimmedLine.startsWith("# Generated:")) {
        equipment.AxixsSaveTime = trimmedLine.section(':', 1).trimmed();
        return true;
    }

    return false; // 不是设备信息行
}

void SingletonAxis::clearEquipmentData(EquipmentAXIS_& equipment)
{
    // 清空试剂区
    qDeleteAll(equipment.reagentZoneAxispos);
    equipment.reagentZoneAxispos.clear();

    // 清空通道区
    qDeleteAll(equipment.pchnAxisPoint);
    equipment.pchnAxisPoint.clear();

    // 清空试杯区
    qDeleteAll(equipment.testTubeZoneAxisPos);
    equipment.testTubeZoneAxisPos.clear();

    // 清空血样区
    qDeleteAll(equipment.bloodSampleAxisPos);
    equipment.bloodSampleAxisPos.clear();

    // 重置其他字段（可选）
    equipment.equipmentType.clear();
    equipment.bsycnFinished = false;
    equipment.OriginAxis = QPoint(0, 0);
    equipment.euqipmentIndex = 0;
    equipment.cleanZoneoffsetRegNedl = QPoint(0, 0);
    equipment.cleanZoneoffsetBlodNedl = QPoint(0, 0);
    equipment.ThrowHoleAxis = QPoint(0, 0);
    equipment.AxixsSaveTime.clear();
}

bool SingletonAxis::importFromCoordinateText(const QString& filePath)
{
    EquipmentAXIS_ newEquipment;
    QFile file(filePath);
    QLOG_DEBUG() << "开始导入坐标文件:" << filePath;

    if (!file.exists()) {
        throw std::runtime_error("文件不存在: " + filePath.toStdString());
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        throw std::runtime_error("无法打开文件进行读取: " + filePath.toStdString());
    }

    QTextStream in(&file);
    in.setCodec("UTF-8");  // 设置编码为UTF-8
    QString currentSection;
    int lineNumber = 0;

    // 使用智能指针或确保异常时的内存清理
    QList<REAGENTZONEAXIS_*> tempReagents;
    QList<ChnAxis_*> tempChannels;
    QList<TRYTHECUPAXIS_*> tempTubes;
    QList<SAMPLEBLOODZONEAXISPOS_*> tempBloodSamples;

    try {
           while (!in.atEnd()) {
               QString line = in.readLine().trimmed();
               lineNumber++;

               // 跳过空行
               if (line.isEmpty()) {
                   continue;
               }

               // 处理节标识行
               if (line.startsWith("#")) {

                   if (parseEquipmentInfoLine(line, newEquipment)) {
                       continue; // 如果成功解析了设备信息，继续下一行
                   }

                   updateCurrentSection(line, currentSection);
                   continue;
               }


               if (currentSection == "Reagent") {
                   REAGENTZONEAXIS_* reagent = parseReagentLine(line, lineNumber);
                   if(reagent)
                        tempReagents.append(reagent);
               }
               else if (currentSection == "Channel") {
                   ChnAxis_* channel = parseChannelLine(line, lineNumber);
                   if(channel){
                       tempChannels.append(channel);
                   }
               }
               else if (currentSection == "TestTube") {
                   TRYTHECUPAXIS_* tube = parseTestTubeLine(line, lineNumber);
                   if(tube){
                       tempTubes.append(tube);
                   }
               }
               else if (currentSection == "Blood") {
                   SAMPLEBLOODZONEAXISPOS_* blood = parseBloodLine(line, lineNumber);
                   if(blood)
                        tempBloodSamples.append(blood);
               } 
           }

           // 所有解析成功，转移数据到equipment
           newEquipment.reagentZoneAxispos = tempReagents;
           newEquipment.pchnAxisPoint = tempChannels;
           newEquipment.testTubeZoneAxisPos = tempTubes;
           newEquipment.bloodSampleAxisPos = tempBloodSamples;

       } catch (const std::exception& e) {
           // 清理临时分配的内存
           qDeleteAll(tempReagents);
           qDeleteAll(tempChannels);
           qDeleteAll(tempTubes);
           qDeleteAll(tempBloodSamples);
           file.close();
           throw std::runtime_error(std::string("解析错误: ") + e.what());
       }
       file.close();

       try{
           EquipmentAXIS_* pequipment = GetpStruct();
           if(!pequipment){
               throw std::runtime_error("Failed to get equipment structure");
           }

           // 清空现有数据
           clearEquipmentData(*pequipment);

           // 复制数据到单例
           *pequipment = newEquipment;

           QLOG_INFO() << "坐标文件导入成功:" << filePath
                       << "行数" << lineNumber
                       << "设备类型" << newEquipment.equipmentType
                       << "试剂区" << newEquipment.reagentZoneAxispos.size()
                       << "通道" << newEquipment.pchnAxisPoint.size()
                       << "试杯区" << newEquipment.testTubeZoneAxisPos.size()
                       << "血样区" << newEquipment.bloodSampleAxisPos.size()
                       << "同步状态" << newEquipment.bsycnFinished;

           return true;
       }catch (const std::exception& e) {
           QLOG_ERROR() << "导入失败:" << e.what();
           return false;
       }
}
