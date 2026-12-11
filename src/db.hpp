#pragma once
#include <libpq-fe.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using Result = std::unique_ptr<PGresult, decltype(&PQclear)>;

// One PostgreSQL connection; use one per thread. Connects using the PG* env variables.
class Db {
public:
    Db() : conn_(PQconnectdb("")) {
        if (PQstatus(conn_) != CONNECTION_OK) {
            std::string err = PQerrorMessage(conn_);
            PQfinish(conn_);
            throw std::runtime_error(err);
        }
    }
    ~Db() { PQfinish(conn_); }
    Db(const Db&) = delete;
    Db& operator=(const Db&) = delete;

    Result exec(const char* sql, const std::vector<std::string>& params = {}) {
        std::vector<const char*> values;
        for (const auto& p : params) values.push_back(p.c_str());
        Result res(PQexecParams(conn_, sql, static_cast<int>(values.size()), nullptr,
                                values.data(), nullptr, nullptr, 0),
                   &PQclear);
        auto status = PQresultStatus(res.get());
        if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK)
            throw std::runtime_error(PQerrorMessage(conn_));
        return res;
    }

private:
    PGconn* conn_;
};
