-- Milestone 5: Widen tbl_Account.UserPW for PBKDF2-HMAC-SHA256 hashes and
-- provision fetch/upgrade stored procedures for C++ CNG verification.
SET NOCOUNT ON;
GO

DECLARE @curLen int = (
    SELECT c.max_length
    FROM sys.columns c
    INNER JOIN sys.objects o ON c.object_id = o.object_id
    WHERE o.schema_id = SCHEMA_ID('dbo')
      AND o.name = 'tbl_Account'
      AND c.name = 'UserPW'
);

IF @curLen IS NOT NULL AND @curLen <> -1 AND @curLen < 256
BEGIN
    DECLARE @isNull bit = (
        SELECT c.is_nullable
        FROM sys.columns c
        INNER JOIN sys.objects o ON c.object_id = o.object_id
        WHERE o.schema_id = SCHEMA_ID('dbo')
          AND o.name = 'tbl_Account'
          AND c.name = 'UserPW'
    );
    IF @isNull = 1
        ALTER TABLE dbo.tbl_Account ALTER COLUMN UserPW varchar(256) NULL;
    ELSE
        ALTER TABLE dbo.tbl_Account ALTER COLUMN UserPW varchar(256) NOT NULL;
END
GO

CREATE OR ALTER PROCEDURE dbo.rsp_AccountAuthFetch
    @userid varchar(40)
AS
BEGIN
    SET NOCOUNT ON;

    DECLARE @IDNum int = -1, @StoredPW varchar(256) = NULL, @GM smallint = 0, @Sex smallint = 1;
    DECLARE @BlockMode int = 0, @BY int = 0, @BM int = 0, @BD int = 0, @BH int = 0, @BMin int = 0;
    DECLARE @BReason varchar(64) = '', @Already bit = 0, @ServerName varchar(20) = '';
    DECLARE @AccStatus int = 0, @RealAge tinyint = 25, @PlayTime int = -1, @Dormancy smallint = 0;
    DECLARE @CanonicalID varchar(40) = @userid;

    SELECT TOP 1
        @IDNum = IDNum, @StoredPW = UserPW, @GM = GameMasterLevel, @Sex = Sex,
        @BlockMode = BlockMode, @BY = BlockYear, @BM = BlockMonth, @BD = BlockDay,
        @BH = BlockHour, @BMin = BlockMin, @BReason = BlockReason,
        @Already = AlreadyMakeChar, @ServerName = ServerName,
        @AccStatus = AccountStatus, @RealAge = RealAge,
        @PlayTime = PlayingTime, @Dormancy = DormancyState, @CanonicalID = ID
    FROM dbo.tbl_Account
    WHERE ID = @userid;

    IF @IDNum = -1 OR @StoredPW IS NULL
    BEGIN
        SELECT -1, '', 0, 1, 0, 0, 0, 0, 0, 0, '', 0, '', 0, 25, -1, 0, @userid;
        RETURN;
    END

    IF @AccStatus = 1 AND @BlockMode = 0
        SET @BlockMode = 1;

    DECLARE @CfgEnabled bit = 0, @CfgStart datetime = '2026-01-01', @CfgEnd datetime = '2099-12-31';
    IF OBJECT_ID('dbo.tbl_DormancyConfig', 'U') IS NOT NULL
    BEGIN
        SELECT TOP 1 @CfgEnabled = Enabled, @CfgStart = StartDate, @CfgEnd = EndDate
        FROM dbo.tbl_DormancyConfig WHERE ConfigID = 1;
    END

    DECLARE @EffectiveDormancy smallint = 0;
    IF @Dormancy = 1
       AND @CfgEnabled = 1
       AND GETDATE() >= @CfgStart
       AND GETDATE() < DATEADD(day, 1, CAST(@CfgEnd AS date))
    BEGIN
        SET @EffectiveDormancy = 1;
    END

    SELECT
        @IDNum,
        @StoredPW,
        @GM,
        @Sex,
        @BlockMode,
        @BY,
        @BM,
        @BD,
        @BH,
        @BMin,
        @BReason,
        CAST(@Already AS int),
        @ServerName,
        @AccStatus,
        CAST(@RealAge AS int),
        @PlayTime,
        @EffectiveDormancy,
        @CanonicalID;
END
GO

CREATE OR ALTER PROCEDURE dbo.rsp_AccountLoginSuccess
    @idnum      int,
    @userIP     varchar(20) = '',
    @macaddress varchar(20) = '',
    @newHash    varchar(256) = NULL
AS
BEGIN
    SET NOCOUNT ON;

    DECLARE @DormancyState smallint = 0, @LastConnect datetime = NULL;
    SELECT TOP 1 @DormancyState = DormancyState, @LastConnect = LastConnect
    FROM dbo.tbl_Account WHERE IDNum = @idnum;

    DECLARE @CfgEnabled bit = 0, @CfgStart datetime = '2026-01-01', @CfgEnd datetime = '2099-12-31', @CfgOfflineDays int = 30;
    IF OBJECT_ID('dbo.tbl_DormancyConfig', 'U') IS NOT NULL
    BEGIN
        SELECT TOP 1 @CfgEnabled = Enabled, @CfgStart = StartDate, @CfgEnd = EndDate, @CfgOfflineDays = OfflineDays
        FROM dbo.tbl_DormancyConfig WHERE ConfigID = 1;
    END

    IF @CfgEnabled = 1
       AND GETDATE() >= @CfgStart
       AND GETDATE() < DATEADD(day, 1, CAST(@CfgEnd AS date))
       AND @DormancyState = 0
       AND @LastConnect IS NOT NULL
       AND DATEDIFF(day, @LastConnect, GETDATE()) >= @CfgOfflineDays
    BEGIN
        UPDATE dbo.tbl_Account SET DormancyState = 1 WHERE IDNum = @idnum;
        SET @DormancyState = 1;
        IF OBJECT_ID('dbo.tbl_DormancyAccount', 'U') IS NOT NULL
        BEGIN
            IF EXISTS (SELECT 1 FROM dbo.tbl_DormancyAccount WHERE IDNum = @idnum AND ServerNum = 100)
                UPDATE dbo.tbl_DormancyAccount
                SET DormancyPoint = 0, DormancyTime = 0, DormancyGetItem = 0, DormancyDate = GETDATE()
                WHERE IDNum = @idnum AND ServerNum = 100;
            ELSE
                INSERT INTO dbo.tbl_DormancyAccount (IDNum, ServerNum, DormancyPoint, DormancyTime, DormancyGetItem, DormancyDate)
                VALUES (@idnum, 100, 0, 0, 0, GETDATE());
        END
    END

    IF @newHash IS NOT NULL AND LEN(@newHash) > 0
        UPDATE dbo.tbl_Account
        SET LastIP = @userIP, LastMac = @macaddress, LastConnect = GETDATE(), UserPW = @newHash
        WHERE IDNum = @idnum;
    ELSE
        UPDATE dbo.tbl_Account
        SET LastIP = @userIP, LastMac = @macaddress, LastConnect = GETDATE()
        WHERE IDNum = @idnum;

    DECLARE @EffectiveDormancy smallint = 0;
    IF @DormancyState = 1
       AND @CfgEnabled = 1
       AND GETDATE() >= @CfgStart
       AND GETDATE() < DATEADD(day, 1, CAST(@CfgEnd AS date))
    BEGIN
        SET @EffectiveDormancy = 1;
    END

    SELECT @EffectiveDormancy;
END
GO

CREATE OR ALTER PROCEDURE dbo.rsp_ManagerAuthFetch
    @userid varchar(40)
AS
BEGIN
    SET NOCOUNT ON;

    DECLARE @IDNum int = -1, @StoredPW varchar(256) = '', @GM int = 0;
    SELECT TOP 1
        @IDNum = IDNum,
        @StoredPW = ISNULL(UserPW, ''),
        @GM = CAST(ISNULL(GameMasterLevel, 0) AS int)
    FROM dbo.tbl_Account
    WHERE ID = @userid AND AccountStatus = 0;

    SELECT @IDNum, @StoredPW, @GM;
END
GO
