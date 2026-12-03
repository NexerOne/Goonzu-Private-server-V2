#include "AccountDBPool.h"
#include "PasswordHash.h"

#include "RichODBC.h"

#include <cstdio>
#include <cstring>

namespace Unified {

namespace {

template <size_t N>
void CopySafe(char (&dst)[N], const char* src) {
    if (!src) {
        dst[0] = '\0';
        return;
    }
    strncpy_s(dst, N, src, _TRUNCATE);
    dst[N - 1] = '\0';
}

bool EnsureConnected(RichODBC& db, const DbConnConfig& cfg) {
    if (db.GetReconnectStat()) {
        return true;
    }
    return db.Connect(
               const_cast<char*>("SQL Server"),
               const_cast<char*>(cfg.server.c_str()),
               const_cast<char*>(cfg.database.c_str()),
               const_cast<char*>(cfg.user.c_str()),
               const_cast<char*>(cfg.password.c_str())) != FALSE;
}

bool ExecFrontLoginSp(RichODBC& db, const DbConnConfig& cfg, const FrontLoginJob& job, FrontLoginDbOutcome& out) {
    out.usPacketUnique = job.usPacketUnique;
    out.usFrontCharID = job.usFrontCharID;
    CopySafe(out.userid, job.userid);
    CopySafe(out.userIP, job.userIP);

    char spFetch[256] = {};
    _snprintf_s(spFetch, sizeof(spFetch), _TRUNCATE, "{call %s.dbo.rsp_AccountAuthFetch ( ? )}", cfg.database.c_str());

    char userid[40] = {};
    CopySafe(userid, job.userid);

    db.Prepare();
    if (db.SetQuery(spFetch) < 0) return false;
    db.SetParam(1, SQL_VARCHAR, userid, sizeof(userid) - 1);

    if (db.ExecSQL() <= 0) {
        return false;
    }

    char storedPW[256] = {};
    int32_t alreadyInt = 0;
    int32_t realAgeInt = 25;

    if (db.FetchData() > 0) {
        db.GetData(1, SQL_C_SLONG, &out.idnum, sizeof(out.idnum));
        db.GetData(2, SQL_C_CHAR, storedPW, sizeof(storedPW));
        storedPW[sizeof(storedPW) - 1] = '\0';
        db.GetData(3, SQL_C_SSHORT, &out.siGameMasterLevel, sizeof(out.siGameMasterLevel));
        db.GetData(4, SQL_C_SSHORT, &out.siSex, sizeof(out.siSex));
        db.GetData(5, SQL_C_SLONG, &out.siBlockMode, sizeof(out.siBlockMode));
        db.GetData(6, SQL_C_SLONG, &out.siBlockYear, sizeof(out.siBlockYear));
        db.GetData(7, SQL_C_SLONG, &out.siBlockMonth, sizeof(out.siBlockMonth));
        db.GetData(8, SQL_C_SLONG, &out.siBlockDay, sizeof(out.siBlockDay));
        db.GetData(9, SQL_C_SLONG, &out.siBlockHour, sizeof(out.siBlockHour));
        db.GetData(10, SQL_C_SLONG, &out.siBlockMin, sizeof(out.siBlockMin));
        db.GetData(11, SQL_C_CHAR, out.szBlockReason, sizeof(out.szBlockReason));
        out.szBlockReason[sizeof(out.szBlockReason) - 1] = '\0';
        db.GetData(12, SQL_C_SLONG, &alreadyInt, sizeof(alreadyInt));
        out.bAlreadyMakeCharSwitch = (alreadyInt != 0);
        db.GetData(13, SQL_C_CHAR, out.szServerName, sizeof(out.szServerName));
        out.szServerName[sizeof(out.szServerName) - 1] = '\0';
        db.GetData(14, SQL_C_SLONG, &out.siAccountStatus, sizeof(out.siAccountStatus));
        db.GetData(15, SQL_C_SLONG, &realAgeInt, sizeof(realAgeInt));
        db.GetData(16, SQL_C_SLONG, &out.siPlayingTime, sizeof(out.siPlayingTime));
        db.GetData(17, SQL_C_SSHORT, &out.siDormancyState, sizeof(out.siDormancyState));
        db.GetData(18, SQL_C_CHAR, out.userid, sizeof(out.userid));
        out.userid[sizeof(out.userid) - 1] = '\0';

        if (!db.IsSuccess()) {
            printf("[Unified::AccountDBPool] rsp_AccountAuthFetch GetData failed for user=%s\n", job.userid);
            SecureZeroMemory(storedPW, sizeof(storedPW));
            return false;
        }

        if (realAgeInt < 0) realAgeInt = 0;
        if (realAgeInt > 255) realAgeInt = 255;
        out.uiRealAge = static_cast<uint8_t>(realAgeInt);
    } else {
        out.idnum = -5;
        SecureZeroMemory(storedPW, sizeof(storedPW));
        return true;
    }

    if (out.idnum <= 0) {
        SecureZeroMemory(storedPW, sizeof(storedPW));
        return true;
    }

    bool needsUpgrade = false;
    bool pwOk = VerifyPassword(job.userpw, storedPW, needsUpgrade);
    SecureZeroMemory(storedPW, sizeof(storedPW));

    if (!pwOk) {
        out.idnum = -2;
        out.siGameMasterLevel = 0;
        return true;
    }

    char newHashBuf[256] = {};
    if (needsUpgrade) {
        std::string upgradedHash;
        if (HashPassword(job.userpw, upgradedHash)) {
            CopySafe(newHashBuf, upgradedHash.c_str());
        }
        if (!upgradedHash.empty()) {
            SecureZeroMemory(&upgradedHash[0], upgradedHash.size());
        }
    }

    char spSuccess[256] = {};
    _snprintf_s(spSuccess, sizeof(spSuccess), _TRUNCATE, "{call %s.dbo.rsp_AccountLoginSuccess ( ?, ?, ?, ? )}", cfg.database.c_str());

    char userip[20] = {};
    char mac[20] = {};
    int32_t gIdNum = out.idnum;
    CopySafe(userip, job.userIP);
    CopySafe(mac, job.macaddress);

    db.Prepare();
    if (db.SetQuery(spSuccess) >= 0) {
        db.SetParam(1, SQL_INTEGER, &gIdNum, sizeof(gIdNum));
        db.SetParam(2, SQL_VARCHAR, userip, sizeof(userip) - 1);
        db.SetParam(3, SQL_VARCHAR, mac, sizeof(mac) - 1);
        db.SetParam(4, SQL_VARCHAR, newHashBuf, sizeof(newHashBuf) - 1);
        if (db.ExecSQL() > 0 && db.FetchData() > 0) {
            db.GetData(1, SQL_C_SSHORT, &out.siDormancyState, sizeof(out.siDormancyState));
        }
    }
    SecureZeroMemory(newHashBuf, sizeof(newHashBuf));
    return true;
}

bool ExecGMToolSp(RichODBC& db, const DbConnConfig& cfg, const GMToolLoginJob& job, GMToolLoginOutcome& out) {
    out.usCharID = job.usCharID;
    CopySafe(out.userid, job.userid);
    out.siMasterLevel = 0;

    char spCall[256] = {};
    _snprintf_s(spCall, sizeof(spCall), _TRUNCATE, "{call %s.dbo.rsp_ManagerAuthFetch ( ? )}", cfg.database.c_str());

    char userid[20] = {};
    CopySafe(userid, job.userid);

    db.Prepare();
    if (db.SetQuery(spCall) < 0) {
        return false;
    }
    db.SetParam(1, SQL_VARCHAR, userid, sizeof(userid) - 1);
    if (db.ExecSQL() <= 0) return false;

    int32_t idnum = -1;
    char storedPW[256] = {};
    int32_t gmLevel = 0;
    if (db.FetchData() > 0) {
        db.GetData(1, SQL_C_SLONG, &idnum, sizeof(idnum));
        db.GetData(2, SQL_C_CHAR, storedPW, sizeof(storedPW));
        storedPW[sizeof(storedPW) - 1] = '\0';
        db.GetData(3, SQL_C_SLONG, &gmLevel, sizeof(gmLevel));
        if (!db.IsSuccess()) {
            printf("[Unified::AccountDBPool] rsp_ManagerAuthFetch GetData failed for user=%s\n", job.userid);
            SecureZeroMemory(storedPW, sizeof(storedPW));
            return false;
        }
    }

    bool needsUpgrade = false;
    bool pwOk = (idnum > 0 && gmLevel > 0) && VerifyPassword(job.userpw, storedPW, needsUpgrade);
    SecureZeroMemory(storedPW, sizeof(storedPW));

    if (!pwOk) {
        out.siMasterLevel = 0;
        return true;
    }

    out.siMasterLevel = gmLevel;
    if (needsUpgrade) {
        std::string upgradedHash;
        if (HashPassword(job.userpw, upgradedHash)) {
            char newHashBuf[256] = {};
            CopySafe(newHashBuf, upgradedHash.c_str());
            char emptyIp[20] = {};
            char emptyMac[20] = {};
            char spSuccess[256] = {};
            _snprintf_s(spSuccess, sizeof(spSuccess), _TRUNCATE, "{call %s.dbo.rsp_AccountLoginSuccess ( ?, ?, ?, ? )}", cfg.database.c_str());
            db.Prepare();
            if (db.SetQuery(spSuccess) >= 0) {
                db.SetParam(1, SQL_INTEGER, &idnum, sizeof(idnum));
                db.SetParam(2, SQL_VARCHAR, emptyIp, sizeof(emptyIp) - 1);
                db.SetParam(3, SQL_VARCHAR, emptyMac, sizeof(emptyMac) - 1);
                db.SetParam(4, SQL_VARCHAR, newHashBuf, sizeof(newHashBuf) - 1);
                if (db.ExecSQL() <= 0) {
                    printf("[Unified::AccountDBPool] rsp_AccountLoginSuccess (GM upgrade) failed for user=%s\n", job.userid);
                }
            }
            SecureZeroMemory(newHashBuf, sizeof(newHashBuf));
        }
        if (!upgradedHash.empty()) {
            SecureZeroMemory(&upgradedHash[0], upgradedHash.size());
        }
    }
    return true;
}

} // namespace

AccountDBPool::~AccountDBPool() {
    Stop();
}

bool AccountDBPool::Start(const DbConnConfig& cfg) {
    Stop();
    cfg_ = cfg;
    if (cfg_.pool_size < 1) cfg_.pool_size = 1;
    if (cfg_.pool_size > 10) cfg_.pool_size = 10;

    workerHealthy_.assign(static_cast<size_t>(cfg_.pool_size), 0);
    running_.store(true);
    workers_.reserve(static_cast<size_t>(cfg_.pool_size));
    for (int i = 0; i < cfg_.pool_size; ++i) {
        workers_.emplace_back(&AccountDBPool::WorkerLoop, this, i);
    }
    return true;
}

void AccountDBPool::Stop() {
    if (!running_.exchange(false)) {
        return;
    }
    queueCv_.notify_all();
    for (auto& t : workers_) {
        if (t.joinable()) {
            t.join();
        }
    }
    workers_.clear();
    workerHealthy_.clear();

    std::lock_guard<std::mutex> lk(queueMutex_);
    for (auto& item : queue_) {
        SecureZeroMemory(&item.frontJob, sizeof(item.frontJob));
        SecureZeroMemory(&item.gmJob, sizeof(item.gmJob));
    }
    queue_.clear();
}

void AccountDBPool::EnqueueFrontLogin(const FrontLoginJob& job, FrontLoginCallback cb) {
    WorkItem item;
    item.type = WorkItem::FRONT_LOGIN;
    item.frontJob = job;
    item.frontCb = std::move(cb);
    {
        std::lock_guard<std::mutex> lk(queueMutex_);
        queue_.push_back(std::move(item));
    }
    queueCv_.notify_one();
}

void AccountDBPool::EnqueueGMToolLogin(const GMToolLoginJob& job, GMToolCallback cb) {
    WorkItem item;
    item.type = WorkItem::GMTOOL_LOGIN;
    item.gmJob = job;
    item.gmCb = std::move(cb);
    {
        std::lock_guard<std::mutex> lk(queueMutex_);
        queue_.push_back(std::move(item));
    }
    queueCv_.notify_one();
}

bool AccountDBPool::IsHealthy() const {
    for (int h : workerHealthy_) {
        if (h != 0) return true;
    }
    return false;
}

size_t AccountDBPool::GetQueueDepth() const {
    std::lock_guard<std::mutex> lk(queueMutex_);
    return queue_.size();
}

void AccountDBPool::WorkerLoop(int workerIndex) {
    RichODBC db;
    if (EnsureConnected(db, cfg_)) {
        workerHealthy_[static_cast<size_t>(workerIndex)] = 1;
    } else {
        printf("[Unified::AccountDBPool] Worker %d initial SQL connect failed (%s/%s)\n",
               workerIndex, cfg_.server.c_str(), cfg_.database.c_str());
    }

    while (running_.load()) {
        WorkItem item;
        {
            std::unique_lock<std::mutex> lk(queueMutex_);
            queueCv_.wait(lk, [this]() { return !running_.load() || !queue_.empty(); });
            if (!running_.load()) {
                break;
            }
            item = std::move(queue_.front());
            queue_.pop_front();
        }

        if (!EnsureConnected(db, cfg_)) {
            workerHealthy_[static_cast<size_t>(workerIndex)] = 0;
            if (item.type == WorkItem::FRONT_LOGIN && item.frontCb) {
                FrontLoginDbOutcome fail;
                fail.usPacketUnique = item.frontJob.usPacketUnique;
                fail.usFrontCharID = item.frontJob.usFrontCharID;
                CopySafe(fail.userid, item.frontJob.userid);
                fail.idnum = -5;
                item.frontCb(fail);
            } else if (item.type == WorkItem::GMTOOL_LOGIN && item.gmCb) {
                GMToolLoginOutcome fail;
                fail.usCharID = item.gmJob.usCharID;
                CopySafe(fail.userid, item.gmJob.userid);
                fail.siMasterLevel = 0;
                item.gmCb(fail);
            }
            SecureZeroMemory(&item.frontJob, sizeof(item.frontJob));
            SecureZeroMemory(&item.gmJob, sizeof(item.gmJob));
            continue;
        }
        workerHealthy_[static_cast<size_t>(workerIndex)] = 1;

        if (item.type == WorkItem::FRONT_LOGIN) {
            FrontLoginDbOutcome outcome;
            if (!ExecFrontLoginSp(db, cfg_, item.frontJob, outcome)) {
                db.Reconnect();
                if (!ExecFrontLoginSp(db, cfg_, item.frontJob, outcome)) {
                    outcome.idnum = -5;
                }
            }
            SecureZeroMemory(&item.frontJob, sizeof(item.frontJob));
            if (item.frontCb) {
                item.frontCb(outcome);
            }
        } else if (item.type == WorkItem::GMTOOL_LOGIN) {
            GMToolLoginOutcome outcome;
            if (!ExecGMToolSp(db, cfg_, item.gmJob, outcome)) {
                db.Reconnect();
                if (!ExecGMToolSp(db, cfg_, item.gmJob, outcome)) {
                    outcome.siMasterLevel = 0;
                }
            }
            SecureZeroMemory(&item.gmJob, sizeof(item.gmJob));
            if (item.gmCb) {
                item.gmCb(outcome);
            }
        }
    }

    workerHealthy_[static_cast<size_t>(workerIndex)] = 0;
    db.Disconnect();
}

} // namespace Unified
