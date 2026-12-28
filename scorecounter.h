#ifndef SCORECOUNTER_H
#define SCORECOUNTER_H

#include <QGraphicsTextItem>
#include <QFont>
#include "gamescene.h"

// 实现全部内联在头文件：即使构建系统漏编译 scorecounter.cpp，
// 也不会出现 ScoreCounter 的 undefined reference 链接错误。
class ScoreCounter
{
public:
    ScoreCounter()
        :m_roundScore(0),m_highScore(0),m_textItem(nullptr)
    {
    }

    void attachToScene(GameScene* sc)
    {
        if(!sc) return;
        if(m_textItem) return;                 // 只挂一次，避免重复叠加

        m_textItem = new QGraphicsTextItem();
        QFont f;
        f.setFamily("Microsoft YaHei");
        f.setBold(true);
        f.setPointSize(20);
        m_textItem->setFont(f);
        m_textItem->setDefaultTextColor(Qt::white);
        m_textItem->setZValue(12);             // 必须在管道(0)、小鸟(1)、结束面板(4/5)之上
        m_textItem->setPos(12,10);

        sc->addItem(m_textItem);               // 不 addItem 就永远不会显示
        updateUi();
    }

    void addRoundScore()
    {
        m_roundScore++;
        updateUi();
    }

    void resetRound()
    {
        m_roundScore = 0;
        updateUi();
    }

    int getRoundScore()const { return m_roundScore; }
    void setHighScore(int hs) { m_highScore = hs; }
    int getHighScore()const { return m_highScore; }
    void setUiVisible(bool v) { if(m_textItem) m_textItem->setVisible(v); }

    void updateUi()
    {
        if(!m_textItem) return;

        m_textItem->setPlainText(QString("得分：%1").arg(m_roundScore));

        // 放到场景右上角：文字变宽时也跟着对齐
        qreal sceneW = 400;
        if(m_textItem->scene()) sceneW = m_textItem->scene()->sceneRect().width();
        m_textItem->setPos(sceneW - m_textItem->boundingRect().width() - 12, 10);
    }

private:
    int m_roundScore;
    int m_highScore;
    QGraphicsTextItem* m_textItem;
};

#endif // SCORECOUNTER_H
