#include "storage.h"

#include <QJsonArray>

#include <set>
#include <stdexcept>

using core::Kind;

namespace
{
    QString q(const std::string & s) { return QString::fromStdString(s); }

    QJsonArray array(const std::vector< std::string > & v)
    {
        QJsonArray a;
        for (const std::string & s : v) a.append(q(s));
        return a;
    }

    std::vector< std::string > strings(const QJsonValue & v)
    {
        std::vector< std::string > r;
        for (const QJsonValue & s : v.toArray())
            if (!s.toString().isEmpty()) r.push_back(s.toString().toStdString());
        return r;
    }

    std::string symbol(const QJsonObject & o, const char * key, const char * fallback)
    {
        const std::string s = o[key].toString().toStdString();
        return s.empty() ? fallback : s;
    }
}

QJsonObject storage::to_json(const core::Machine & m)
{
    QJsonArray states, edges;
    bool stays = false;
    for (const core::State & s : m.states)
        states.append(QJsonObject{{"id", s.id}, {"name", q(s.name)}, {"accepting", s.accepting},
                                  {"x", s.x}, {"y", s.y}});
    for (const core::Edge & e : m.edges)
    {
        QJsonArray moves;
        for (const core::Rule & r : e.rules)
        {
            QJsonObject move{{"read", q(r.read)}};
            if (m.kind == Kind::PDA) { move["pop"] = q(r.pop); move["push"] = array(r.push); }
            if (m.kind == Kind::TM) { move["write"] = q(r.write); move["move"] = QString(QChar(r.move)); }
            stays = stays || (m.kind == Kind::TM && r.move == 'N');
            moves.append(move);
        }
        edges.append(QJsonObject{{"from", e.from}, {"to", e.to}, {"moves", moves}});
    }
    QJsonObject o{{"start", m.start}, {"alphabet", array(m.alphabet)}, {"states", states}, {"edges", edges}};
    if (m.kind == Kind::PDA)
    {
        o["stackStart"] = q(m.bottom);
        o["acceptBy"] = m.empty_stack ? "empty stack" : "final state";
    }
    if (m.kind == Kind::TM) o["blank"] = q(m.blank);
    if (!m.description.empty()) o["description"] = q(m.description);
    if (stays) o["version"] = 2;                // version 0.2 of the app would read N as R
    return o;
}

core::Machine storage::from_json(Kind kind, const QJsonObject & o)
{
    if (!o["states"].isArray() || !o["edges"].isArray())
        throw std::runtime_error("The file has no list of states and edges.");
    core::Machine m;
    m.kind = kind;
    m.start = o["start"].toInt(-1);
    m.alphabet = strings(o["alphabet"]);
    m.bottom = symbol(o, "stackStart", "Z");
    m.empty_stack = o["acceptBy"].toString() == "empty stack";
    m.blank = symbol(o, "blank", m.blank.c_str());
    m.description = o["description"].toString().toStdString();

    std::set< int > ids;
    for (const QJsonValue & v : o["states"].toArray())
    {
        core::State s;
        s.id = v["id"].toInt(-1);
        s.name = v["name"].toString().toStdString();
        s.accepting = v["accepting"].toBool();
        s.x = v["x"].toDouble();
        s.y = v["y"].toDouble();
        if (s.id < 0 || s.name.empty() || !ids.insert(s.id).second)
            throw std::runtime_error("The file contains an invalid state.");
        m.states.push_back(s);
    }
    for (const QJsonValue & v : o["edges"].toArray())
    {
        core::Edge e;
        e.from = v["from"].toInt(-1);
        e.to = v["to"].toInt(-1);
        for (const QJsonValue & w : v["moves"].toArray())
        {
            core::Rule r;
            r.read = w["read"].toString().toStdString();
            if (kind == Kind::PDA)
            {
                r.pop = w["pop"].toString().toStdString();
                r.push = strings(w["push"]);
            }
            if (kind == Kind::TM)
            {
                r.write = w["write"].toString().toStdString();
                const QString move = w["move"].toString();
                r.move = move == "L" ? 'L' : move == "N" ? 'N' : 'R';
            }
            const bool needs_read = kind == Kind::DFA || kind == Kind::TM;
            if ((needs_read && r.read.empty()) || (kind == Kind::TM && r.write.empty()))
                throw std::runtime_error("The file contains an invalid move.");
            e.rules.push_back(r);
        }
        if (!ids.count(e.from) || !ids.count(e.to) || e.rules.empty() || m.edge(e.from, e.to))
            throw std::runtime_error("The file contains an invalid edge.");
        m.edges.push_back(e);
    }
    if (!ids.count(m.start)) m.start = -1;
    return m;
}
