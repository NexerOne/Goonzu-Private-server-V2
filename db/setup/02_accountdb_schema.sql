-- Step 2: Reconstructed GZAccountDB schema & stored procedures matching AccountDBManager & GameDB cross-DB calls.
USE [GZAccountDB];
GO

SET ANSI_NULLS ON;
GO
SET QUOTED_IDENTIFIER ON;
GO

IF OBJECT_ID(N'dbo.tbl_Account', N'U') IS NULL
BEGIN
    CREATE TABLE [dbo].[tbl_Account](
        [IDNum]           [int] IDENTITY(1,1) NOT NULL PRIMARY KEY,
        [ID]              [varchar](40) NOT NULL UNIQUE,
        [UserPW]          [varchar](40) NOT NULL,
        [GameMasterLevel] [smallint] NOT NULL CONSTRAINT [DF_tbl_Account_GM] DEFAULT ((0)),
        [Sex]             [smallint] NOT NULL CONSTRAINT [DF_tbl_Account_Sex] DEFAULT ((1)),
        [BlockMode]       [int] NOT NULL CONSTRAINT [DF_tbl_Account_BlockMode] DEFAULT ((0)),
        [BlockYear]       [int] NOT NULL CONSTRAINT [DF_tbl_Account_BlockYear] DEFAULT ((0)),
        [BlockMonth]      [int] NOT NULL CONSTRAINT [DF_tbl_Account_BlockMonth] DEFAULT ((0)),
        [BlockDay]        [int] NOT NULL CONSTRAINT [DF_tbl_Account_BlockDay] DEFAULT ((0)),
        [BlockHour]       [int] NOT NULL CONSTRAINT [DF_tbl_Account_BlockHour] DEFAULT ((0)),
        [BlockMin]        [int] NOT NULL CONSTRAINT [DF_tbl_Account_BlockMin] DEFAULT ((0)),
        [BlockReason]     [varchar](64) NOT NULL CONSTRAINT [DF_tbl_Account_BlockReason] DEFAULT (('')),
        [AlreadyMakeChar] [bit] NOT NULL CONSTRAINT [DF_tbl_Account_AlreadyMakeChar] DEFAULT ((0)),
        [MakeNumber]      [int] NOT NULL CONSTRAINT [DF_tbl_Account_MakeNumber] DEFAULT ((0)),
        [ServerName]      [varchar](20) NOT NULL CONSTRAINT [DF_tbl_Account_ServerName] DEFAULT (('')),
        [AccountStatus]   [int] NOT NULL CONSTRAINT [DF_tbl_Account_AccountStatus] DEFAULT ((0)),
        [RealAge]         [tinyint] NOT NULL CONSTRAINT [DF_tbl_Account_RealAge] DEFAULT ((25)),
        [PlayingTime]     [int] NOT NULL CONSTRAINT [DF_tbl_Account_PlayingTime] DEFAULT ((-1)),
        [DormancyState]   [smallint] NOT NULL CONSTRAINT [DF_tbl_Account_DormancyState] DEFAULT ((0)),
        [Country]         [int] NOT NULL CONSTRAINT [DF_tbl_Account_Country] DEFAULT ((0)),
        [ShowCountry]     [tinyint] NOT NULL CONSTRAINT [DF_tbl_Account_ShowCountry] DEFAULT ((0)),
        [ShowPuchikomi]   [tinyint] NOT NULL CONSTRAINT [DF_tbl_Account_ShowPuchikomi] DEFAULT ((1)),
        [AttendanceDay]   [int] NOT NULL CONSTRAINT [DF_tbl_Account_AttendanceDay] DEFAULT ((1)),
        [LastIP]          [varchar](20) NULL,
        [LastMac]         [varchar](20) NULL,
        [LastConnect]     [datetime] NOT NULL CONSTRAINT [DF_tbl_Account_LastConnect] DEFAULT (GETDATE()),
        [RegDate]         [datetime] NOT NULL CONSTRAINT [DF_tbl_Account_RegDate] DEFAULT (GETDATE())
    );
END
GO

IF OBJECT_ID(N'dbo.tbl_CurrentUsers', N'U') IS NULL
BEGIN
    CREATE TABLE [dbo].[tbl_CurrentUsers](
        [RegDate]   [datetime] NOT NULL CONSTRAINT [DF_tbl_CurrentUsers_RegDate] DEFAULT (GETDATE()),
        [UserNum]   [int] NOT NULL
    );
END
GO

IF OBJECT_ID(N'dbo.tbl_ServerUserNum', N'U') IS NULL
BEGIN
    CREATE TABLE [dbo].[tbl_ServerUserNum](
        [RegDate]    [datetime] NOT NULL CONSTRAINT [DF_tbl_ServerUserNum_RegDate] DEFAULT (GETDATE()),
        [ServerName] [varchar](20) NOT NULL,
        [ServerIP]   [varchar](20) NOT NULL,
        [UserNum]    [int] NOT NULL
    );
END
GO

IF OBJECT_ID(N'dbo.tbl_DormancyConfig', N'U') IS NULL
BEGIN
    CREATE TABLE [dbo].[tbl_DormancyConfig](
        [ConfigID]     [int] NOT NULL PRIMARY KEY,
        [Enabled]      [bit] NOT NULL CONSTRAINT [DF_tbl_DormancyConfig_Enabled] DEFAULT ((0)),
        [StartDate]    [datetime] NOT NULL CONSTRAINT [DF_tbl_DormancyConfig_StartDate] DEFAULT ('2026-01-01'),
        [EndDate]      [datetime] NOT NULL CONSTRAINT [DF_tbl_DormancyConfig_EndDate] DEFAULT ('2099-12-31'),
        [OfflineDays]  [int] NOT NULL CONSTRAINT [DF_tbl_DormancyConfig_OfflineDays] DEFAULT ((30)),
        [DurationDays] [int] NOT NULL CONSTRAINT [DF_tbl_DormancyConfig_DurationDays] DEFAULT ((30)),
        [UpdatedAt]    [datetime] NOT NULL CONSTRAINT [DF_tbl_DormancyConfig_UpdatedAt] DEFAULT (GETDATE())
    );
END
GO
IF NOT EXISTS (SELECT 1 FROM dbo.tbl_DormancyConfig WHERE ConfigID = 1)
    INSERT INTO dbo.tbl_DormancyConfig (ConfigID, Enabled, StartDate, EndDate, OfflineDays, DurationDays)
    VALUES (1, 0, '2026-01-01', '2099-12-31', 30, 30);
GO

IF OBJECT_ID(N'dbo.tbl_DormancyAccount', N'U') IS NULL
BEGIN
    CREATE TABLE [dbo].[tbl_DormancyAccount](
        [IDNum]           [int] NOT NULL,
        [ServerNum]       [int] NOT NULL,
        [DormancyPoint]   [int] NOT NULL CONSTRAINT [DF_tbl_DormancyAccount_Point] DEFAULT ((0)),
        [DormancyTime]    [int] NOT NULL CONSTRAINT [DF_tbl_DormancyAccount_Time] DEFAULT ((0)),
        [DormancyGetItem] [tinyint] NOT NULL CONSTRAINT [DF_tbl_DormancyAccount_GetItem] DEFAULT ((0)),
        [DormancyDate]    [datetime] NULL,
        CONSTRAINT [PK_tbl_DormancyAccount] PRIMARY KEY ([IDNum], [ServerNum])
    );
END
GO

IF OBJECT_ID(N'dbo.rsp_IDNumGet', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_IDNumGet];
GO
CREATE PROCEDURE [dbo].[rsp_IDNumGet]
    @userid         varchar(40),
    @userpw         varchar(40),
    @userIP         varchar(20) = '',
    @jumin          varchar(20) = '',
    @macaddress     varchar(20) = '',
    @requestTime    varchar(30) = '',
    @mkey1          varchar(40) = '',
    @mkey2          varchar(40) = '',
    @key            varchar(40) = '',
    @accountstatus  int = 0
AS
BEGIN
    SET NOCOUNT ON;
    DECLARE @IDNum int = -1, @StoredPW varchar(40) = NULL, @GM smallint = 0;
    DECLARE @BlockMode int = 0, @BY int = 0, @BM int = 0, @BD int = 0, @BH int = 0, @BMin int = 0;
    DECLARE @BReason varchar(64) = '', @Already bit = 0, @ServerName varchar(20) = '';
    DECLARE @AccStatus int = 0, @RealAge tinyint = 25;
    DECLARE @DormancyState smallint = 0, @LastConnect datetime = NULL;

    SELECT TOP 1
        @IDNum = IDNum, @StoredPW = UserPW, @GM = GameMasterLevel,
        @BlockMode = BlockMode, @BY = BlockYear, @BM = BlockMonth, @BD = BlockDay,
        @BH = BlockHour, @BMin = BlockMin, @BReason = BlockReason,
        @Already = AlreadyMakeChar, @ServerName = ServerName,
        @AccStatus = AccountStatus, @RealAge = RealAge,
        @DormancyState = DormancyState, @LastConnect = LastConnect
    FROM dbo.tbl_Account WHERE ID = @userid;

    IF @IDNum = -1 OR @StoredPW IS NULL OR @StoredPW <> @userpw
    BEGIN
        SELECT -1, 0, 0, 0, 0, 0, 0, 0, '', 0, '', 0, @userid, 25;
        RETURN;
    END

    IF @AccStatus = 1 AND @BlockMode = 0
        SET @BlockMode = 1;

    DECLARE @CfgEnabled bit = 0, @CfgStart datetime = '2026-01-01', @CfgEnd datetime = '2099-12-31', @CfgOfflineDays int = 30;
    SELECT TOP 1 @CfgEnabled = Enabled, @CfgStart = StartDate, @CfgEnd = EndDate, @CfgOfflineDays = OfflineDays
    FROM dbo.tbl_DormancyConfig WHERE ConfigID = 1;

    IF @CfgEnabled = 1
       AND GETDATE() >= @CfgStart
       AND GETDATE() < DATEADD(day, 1, CAST(@CfgEnd AS date))
       AND @DormancyState = 0
       AND @LastConnect IS NOT NULL
       AND DATEDIFF(day, @LastConnect, GETDATE()) >= @CfgOfflineDays
    BEGIN
        UPDATE dbo.tbl_Account SET DormancyState = 1 WHERE IDNum = @IDNum;
        IF EXISTS (SELECT 1 FROM dbo.tbl_DormancyAccount WHERE IDNum = @IDNum AND ServerNum = 100)
            UPDATE dbo.tbl_DormancyAccount
            SET DormancyPoint = 0, DormancyTime = 0, DormancyGetItem = 0, DormancyDate = GETDATE()
            WHERE IDNum = @IDNum AND ServerNum = 100;
        ELSE
            INSERT INTO dbo.tbl_DormancyAccount (IDNum, ServerNum, DormancyPoint, DormancyTime, DormancyGetItem, DormancyDate)
            VALUES (@IDNum, 100, 0, 0, 0, GETDATE());
    END

    UPDATE dbo.tbl_Account SET LastIP = @userIP, LastMac = @macaddress, LastConnect = GETDATE() WHERE IDNum = @IDNum;

    SELECT @IDNum, @GM, @BlockMode, @BY, @BM, @BD, @BH, @BMin, @BReason,
           CAST(@Already AS int), @ServerName, @AccStatus, @userid, CAST(@RealAge AS int);
END
GO

IF OBJECT_ID(N'dbo.rsp_GameAuth', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_GameAuth];
GO
CREATE PROCEDURE [dbo].[rsp_GameAuth]
    @userid varchar(40),
    @userpw varchar(40),
    @idnum  int
AS
BEGIN
    SET NOCOUNT ON;
    DECLARE @FoundID int = -1, @StoredPW varchar(40) = NULL, @GM smallint = 0, @Sex smallint = 1;
    DECLARE @BlockMode int = 0, @BY int = 0, @BM int = 0, @BD int = 0, @BH int = 0, @BMin int = 0;
    DECLARE @BReason varchar(64) = '', @AccStatus int = 0, @PlayTime int = -1, @Dormancy smallint = 0;

    SELECT TOP 1
        @FoundID = IDNum, @StoredPW = UserPW, @GM = GameMasterLevel, @Sex = Sex,
        @BlockMode = BlockMode, @BY = BlockYear, @BM = BlockMonth, @BD = BlockDay,
        @BH = BlockHour, @BMin = BlockMin, @BReason = BlockReason,
        @AccStatus = AccountStatus, @PlayTime = PlayingTime, @Dormancy = DormancyState
    FROM dbo.tbl_Account WHERE IDNum = @idnum AND ID = @userid;

    IF @FoundID = -1 OR @StoredPW IS NULL OR @StoredPW <> @userpw
    BEGIN
        SELECT -1, 0, 1, 0, 0, 0, 0, 0, 0, '', 0, -1, 0;
        RETURN;
    END

    IF @AccStatus = 1 AND @BlockMode = 0
        SET @BlockMode = 1;

    DECLARE @CfgEnabled bit = 0, @CfgStart datetime = '2026-01-01', @CfgEnd datetime = '2099-12-31';
    SELECT TOP 1 @CfgEnabled = Enabled, @CfgStart = StartDate, @CfgEnd = EndDate
    FROM dbo.tbl_DormancyConfig WHERE ConfigID = 1;

    DECLARE @EffectiveDormancy smallint = 0;
    IF @Dormancy = 1
       AND @CfgEnabled = 1
       AND GETDATE() >= @CfgStart
       AND GETDATE() < DATEADD(day, 1, CAST(@CfgEnd AS date))
    BEGIN
        SET @EffectiveDormancy = 1;
    END

    SELECT @FoundID, @GM, @Sex, @BlockMode, @BY, @BM, @BD, @BH, @BMin,
           @BReason, @AccStatus, @PlayTime, @EffectiveDormancy;
END
GO

IF OBJECT_ID(N'dbo.rsp_IsManager', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_IsManager];
GO
CREATE PROCEDURE [dbo].[rsp_IsManager]
    @userid varchar(40),
    @userpw varchar(40)
AS
BEGIN
    SET NOCOUNT ON;
    DECLARE @GM smallint = 0;
    SELECT TOP 1 @GM = GameMasterLevel FROM dbo.tbl_Account WHERE ID = @userid AND UserPW = @userpw AND AccountStatus = 0;
    SELECT ISNULL(@GM, 0);
END
GO

IF OBJECT_ID(N'dbo.rsp_PersonStatistics', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_PersonStatistics];
GO
CREATE PROCEDURE [dbo].[rsp_PersonStatistics] @servername varchar(20) AS
BEGIN SET NOCOUNT ON; SELECT 0, 0; END
GO

IF OBJECT_ID(N'dbo.rsp_CurrentUsersSet', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_CurrentUsersSet];
GO
CREATE PROCEDURE [dbo].[rsp_CurrentUsersSet] @usernum int AS
BEGIN SET NOCOUNT ON; INSERT INTO dbo.tbl_CurrentUsers (UserNum) VALUES (@usernum); END
GO

IF OBJECT_ID(N'dbo.rsp_RecordServerUserNum', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_RecordServerUserNum];
GO
CREATE PROCEDURE [dbo].[rsp_RecordServerUserNum] @servername varchar(20), @serverip varchar(20), @usernum int AS
BEGIN SET NOCOUNT ON; INSERT INTO dbo.tbl_ServerUserNum (ServerName, ServerIP, UserNum) VALUES (@servername, @serverip, @usernum); END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_UserCount', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_UserCount];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_UserCount] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT ISNULL(MAX(UserNum), 0), ISNULL(MIN(UserNum), 0), ISNULL(AVG(UserNum), 0) FROM dbo.tbl_CurrentUsers; END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_UserInfo', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_UserInfo];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_UserInfo] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT 0, COUNT(*), 0, 0, 0, 0, 0, 0 FROM dbo.tbl_Account; END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_WeekUserLevel', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_WeekUserLevel];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_WeekUserLevel] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT 1, 0 WHERE 1 = 0; END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_NewUserLevel', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_NewUserLevel];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_NewUserLevel] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT 1, 0 WHERE 1 = 0; END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_ActiveUserLevel', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_ActiveUserLevel];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_ActiveUserLevel] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT 1, 0 WHERE 1 = 0; END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_TotalUserAgeGender', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_TotalUserAgeGender];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_TotalUserAgeGender] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT 1, 0, 0 WHERE 1 = 0; END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_WeekUserAgeGender', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_WeekUserAgeGender];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_WeekUserAgeGender] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT 1, 0, 0 WHERE 1 = 0; END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_NewUserAgeGender', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_NewUserAgeGender];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_NewUserAgeGender] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT 1, 0, 0 WHERE 1 = 0; END
GO

IF OBJECT_ID(N'dbo.rsp_Statistics_ActiveUserAgeGender', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_Statistics_ActiveUserAgeGender];
GO
CREATE PROCEDURE [dbo].[rsp_Statistics_ActiveUserAgeGender] @dt datetime AS
BEGIN SET NOCOUNT ON; SELECT 1, 0, 0 WHERE 1 = 0; END
GO

-- Cross-DB procedures invoked by GoonzuSpecial01 stored procedures
IF OBJECT_ID(N'dbo.rasp_GetAccountInfoByCreatePerson', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_GetAccountInfoByCreatePerson];
GO
CREATE PROCEDURE [dbo].[rasp_GetAccountInfoByCreatePerson]
    @IDNum      int,
    @ID         varchar(40) OUTPUT,
    @MakeNumber int OUTPUT,
    @gender     tinyint OUTPUT
AS
BEGIN
    SET NOCOUNT ON;
    SET @ID = NULL;
    SET @MakeNumber = 0;
    SET @gender = 1;

    SELECT
        @ID = ID,
        @MakeNumber = MakeNumber,
        @gender = CAST(Sex AS tinyint)
    FROM dbo.tbl_Account
    WHERE IDNum = @IDNum;
END
GO

IF OBJECT_ID(N'dbo.rasp_GetAccountInfo', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_GetAccountInfo];
GO
CREATE PROCEDURE [dbo].[rasp_GetAccountInfo]
    @ID             varchar(40),
    @PW             varchar(40) = NULL OUTPUT,
    @SSN            varchar(20) = NULL OUTPUT,
    @WarnMode       int = NULL OUTPUT,
    @BlockMode      int = NULL OUTPUT,
    @BlockReason    varchar(200) = NULL OUTPUT,
    @BlockStartDate datetime = NULL OUTPUT,
    @BlockEndDate   datetime = NULL OUTPUT
AS
BEGIN
    SET NOCOUNT ON;
    SET @PW = NULL;
    SET @SSN = '';
    SET @WarnMode = 0;
    SET @BlockMode = 0;
    SET @BlockReason = '';
    SET @BlockStartDate = NULL;
    SET @BlockEndDate = NULL;

    SELECT TOP 1
        @PW = UserPW,
        @BlockMode = BlockMode,
        @BlockReason = BlockReason
    FROM dbo.tbl_Account
    WHERE ID = @ID;

    SELECT IDNum, ID, GameMasterLevel, Sex, BlockMode, AccountStatus, ServerName, RegDate
    FROM dbo.tbl_Account
    WHERE ID = @ID;
END
GO

IF OBJECT_ID(N'dbo.rasp_TodayNewUserNum', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_TodayNewUserNum];
GO
CREATE PROCEDURE [dbo].[rasp_TodayNewUserNum] @TodayNewUserNum bigint OUTPUT AS
BEGIN SET NOCOUNT ON; SELECT @TodayNewUserNum = COUNT(*) FROM dbo.tbl_Account WHERE CAST(RegDate AS DATE) = CAST(GETDATE() AS DATE); END
GO

IF OBJECT_ID(N'dbo.rasp_PersonMakeCountAdd', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_PersonMakeCountAdd];
GO
CREATE PROCEDURE [dbo].[rasp_PersonMakeCountAdd] @IDNum int AS
BEGIN SET NOCOUNT ON; UPDATE dbo.tbl_Account SET MakeNumber = MakeNumber + 1, AlreadyMakeChar = 1 WHERE IDNum = @IDNum; END
GO

IF OBJECT_ID(N'dbo.rasp_UpdateServerName', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_UpdateServerName];
GO
CREATE PROCEDURE [dbo].[rasp_UpdateServerName] @IDNum int, @ServerName varchar(20) AS
BEGIN SET NOCOUNT ON; UPDATE dbo.tbl_Account SET ServerName = @ServerName WHERE IDNum = @IDNum; END
GO

IF OBJECT_ID(N'dbo.rasp_GetAccountInfoByPersonInfoGet', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_GetAccountInfoByPersonInfoGet];
GO
CREATE PROCEDURE [dbo].[rasp_GetAccountInfoByPersonInfoGet]
    @idnum int, @ServerNum int, @AttendanceDay int OUTPUT, @TodayFirstConnect tinyint OUTPUT,
    @MasterLevel int OUTPUT, @NewAccount tinyint OUTPUT, @GameEvent tinyint OUTPUT,
    @WinPrizeEvent tinyint OUTPUT, @Country int OUTPUT, @ShowCountry tinyint OUTPUT,
    @IP varchar(20) OUTPUT, @ShowPuchikomi tinyint OUTPUT, @cr_date datetime OUTPUT,
    @DormancyGetItem tinyint OUTPUT, @DorMancyPoint int OUTPUT, @DormancyTime int OUTPUT,
    @DormancyDate datetime = NULL OUTPUT, @Year tinyint = 0 OUTPUT
AS
BEGIN
    SET NOCOUNT ON;
    SET @AttendanceDay = 1; SET @TodayFirstConnect = 0; SET @MasterLevel = 0;
    SET @NewAccount = 0; SET @GameEvent = 0; SET @WinPrizeEvent = 0;
    SET @Country = 0; SET @ShowCountry = 0; SET @IP = '127.0.0.1';
    SET @ShowPuchikomi = 1; SET @cr_date = GETDATE();
    SET @DormancyGetItem = 0; SET @DorMancyPoint = 0; SET @DormancyTime = 0;
    SET @DormancyDate = NULL; SET @Year = 0;

    DECLARE @AccDormancyState smallint = 0;
    SELECT @AttendanceDay = AttendanceDay, @MasterLevel = GameMasterLevel, @Country = Country,
           @ShowCountry = ShowCountry, @IP = ISNULL(LastIP, '127.0.0.1'),
           @ShowPuchikomi = ShowPuchikomi, @cr_date = RegDate,
           @AccDormancyState = DormancyState
    FROM dbo.tbl_Account WHERE IDNum = @idnum;

    SELECT TOP 1
        @DormancyGetItem = DormancyGetItem,
        @DorMancyPoint   = DormancyPoint,
        @DormancyTime    = DormancyTime,
        @DormancyDate    = DormancyDate
    FROM dbo.tbl_DormancyAccount
    WHERE IDNum = @idnum AND ServerNum = @ServerNum;

    IF @@ROWCOUNT = 0
    BEGIN
        SELECT TOP 1
            @DormancyGetItem = DormancyGetItem,
            @DorMancyPoint   = DormancyPoint,
            @DormancyTime    = DormancyTime,
            @DormancyDate    = DormancyDate
        FROM dbo.tbl_DormancyAccount
        WHERE IDNum = @idnum
        ORDER BY DormancyDate DESC;
    END

    IF @AccDormancyState = 1 AND @DormancyDate IS NULL
        SET @DormancyDate = GETDATE();
END
GO

IF OBJECT_ID(N'dbo.rasp_MacroCheck', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_MacroCheck];
GO
CREATE PROCEDURE [dbo].[rasp_MacroCheck]
    @IDNum int, @ServerName varchar(20), @CharName varchar(20), @ProcessName varchar(100), @IP varchar(20), @MacroCount int OUTPUT
AS
BEGIN SET NOCOUNT ON; SET @MacroCount = 0; END
GO

IF OBJECT_ID(N'dbo.rasp_CheckSecondKey', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_CheckSecondKey];
GO
CREATE PROCEDURE [dbo].[rasp_CheckSecondKey] @IDNum int = 0, @Key varchar(40) = '' AS
BEGIN SET NOCOUNT ON; SELECT 1; END
GO

IF OBJECT_ID(N'dbo.rasp_SystemRewardCharNameChange', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_SystemRewardCharNameChange];
GO
CREATE PROCEDURE [dbo].[rasp_SystemRewardCharNameChange] @ServerName varchar(20) = '', @OldName varchar(20) = '', @NewName varchar(20) = '' AS
BEGIN SET NOCOUNT ON; END
GO

IF OBJECT_ID(N'dbo.rasp_ServerEventClear', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_ServerEventClear];
GO
CREATE PROCEDURE [dbo].[rasp_ServerEventClear] @ServerUnique smallint = 0 AS
BEGIN SET NOCOUNT ON; END
GO

IF OBJECT_ID(N'dbo.rasp_ServerEventRankInfo', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_ServerEventRankInfo];
GO
CREATE PROCEDURE [dbo].[rasp_ServerEventRankInfo] AS
BEGIN SET NOCOUNT ON; SELECT 0, 0, 0 WHERE 1 = 0; END
GO

IF OBJECT_ID(N'dbo.rasp_ServerEventScoreAdd', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_ServerEventScoreAdd];
GO
CREATE PROCEDURE [dbo].[rasp_ServerEventScoreAdd] @ScoreType int = 0, @ServerUnique smallint = 0, @OpenCount int = 0, @AddScore int = 0 AS
BEGIN SET NOCOUNT ON; END
GO

IF OBJECT_ID(N'dbo.rasp_GetPuchikomi', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_GetPuchikomi];
GO
CREATE PROCEDURE [dbo].[rasp_GetPuchikomi]
    @ID             varchar(40),
    @ShowPuchikomi  tinyint OUTPUT
AS
BEGIN
    SET NOCOUNT ON;
    SET @ShowPuchikomi = 1;
    SELECT TOP 1 @ShowPuchikomi = ShowPuchikomi FROM dbo.tbl_Account WHERE ID = @ID;
END
GO

IF OBJECT_ID(N'dbo.rasp_SetPuchikomi', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_SetPuchikomi];
GO
CREATE PROCEDURE [dbo].[rasp_SetPuchikomi]
    @ID             varchar(40),
    @ShowPuchikomi  tinyint
AS
BEGIN
    SET NOCOUNT ON;
    UPDATE dbo.tbl_Account SET ShowPuchikomi = @ShowPuchikomi WHERE ID = @ID;
END
GO

IF OBJECT_ID(N'dbo.rasp_SetCountry', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_SetCountry];
GO
CREATE PROCEDURE [dbo].[rasp_SetCountry]
    @IDNum   int,
    @Country int
AS
BEGIN
    SET NOCOUNT ON;
    UPDATE dbo.tbl_Account SET Country = @Country WHERE IDNum = @IDNum;
    RETURN 1;
END
GO

IF OBJECT_ID(N'dbo.rasp_SetShowCountry', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_SetShowCountry];
GO
CREATE PROCEDURE [dbo].[rasp_SetShowCountry]
    @IDNum       int,
    @ShowCountry tinyint
AS
BEGIN
    SET NOCOUNT ON;
    UPDATE dbo.tbl_Account SET ShowCountry = @ShowCountry WHERE IDNum = @IDNum;
    RETURN 1;
END
GO

IF OBJECT_ID(N'dbo.rasp_AttendGet', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_AttendGet];
GO
CREATE PROCEDURE [dbo].[rasp_AttendGet]
    @IDNum       int,
    @Type        tinyint = 0,
    @EventStart  datetime = NULL,
    @EventEnd    datetime = NULL,
    @AttendCount int = 0 OUTPUT,
    @RewardDay   int = 0 OUTPUT
AS
BEGIN
    SET NOCOUNT ON;
    SET @AttendCount = 1;
    SET @RewardDay = 0;
    SELECT TOP 1 @AttendCount = AttendanceDay FROM dbo.tbl_Account WHERE IDNum = @IDNum;
    RETURN 1;
END
GO

IF OBJECT_ID(N'dbo.rasp_AttendSet', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_AttendSet];
GO
CREATE PROCEDURE [dbo].[rasp_AttendSet]
    @IDNum     int,
    @Type      tinyint = 0,
    @AttendDay datetime = NULL
AS
BEGIN
    SET NOCOUNT ON;
    UPDATE dbo.tbl_Account SET AttendanceDay = AttendanceDay + 1 WHERE IDNum = @IDNum;
    RETURN 1;
END
GO

IF OBJECT_ID(N'dbo.rasp_GameEventSet', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_GameEventSet];
GO
CREATE PROCEDURE [dbo].[rasp_GameEventSet]
    @IDNum         int,
    @PersonID      int = 0,
    @GameEvent     tinyint = 0,
    @WinPrizeEvent tinyint = 0
AS
BEGIN
    SET NOCOUNT ON;
END
GO

IF OBJECT_ID(N'dbo.rasp_BlockAccount', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_BlockAccount];
GO
CREATE PROCEDURE [dbo].[rasp_BlockAccount]
    @IDNum int
AS
BEGIN
    SET NOCOUNT ON;
    UPDATE dbo.tbl_Account SET BlockMode = 1, AccountStatus = 1 WHERE IDNum = @IDNum;
END
GO

IF OBJECT_ID(N'dbo.rasp_BlockUser', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_BlockUser];
GO
CREATE PROCEDURE [dbo].[rasp_BlockUser]
    @IDNum       int,
    @BlockMode   int,
    @Day         int,
    @BlockReason varchar(200),
    @UnBlockDate smalldatetime = NULL OUTPUT,
    @WarnMode    tinyint = 0 OUTPUT
AS
BEGIN
    SET NOCOUNT ON;
    DECLARE @Until datetime = CASE WHEN @Day > 0 THEN DATEADD(day, @Day, GETDATE()) ELSE GETDATE() END;
    SET @UnBlockDate = CAST(@Until AS smalldatetime);
    SET @WarnMode = 0;

    UPDATE dbo.tbl_Account
    SET BlockMode   = @BlockMode,
        BlockYear   = CASE WHEN @BlockMode > 0 AND @Day > 0 THEN DATEPART(year, @Until) ELSE 0 END,
        BlockMonth  = CASE WHEN @BlockMode > 0 AND @Day > 0 THEN DATEPART(month, @Until) ELSE 0 END,
        BlockDay    = CASE WHEN @BlockMode > 0 AND @Day > 0 THEN DATEPART(day, @Until) ELSE 0 END,
        BlockHour   = CASE WHEN @BlockMode > 0 AND @Day > 0 THEN DATEPART(hour, @Until) ELSE 0 END,
        BlockMin    = CASE WHEN @BlockMode > 0 AND @Day > 0 THEN DATEPART(minute, @Until) ELSE 0 END,
        BlockReason = LEFT(ISNULL(@BlockReason, ''), 64)
    WHERE IDNum = @IDNum;
    RETURN 1;
END
GO

IF OBJECT_ID(N'dbo.rasp_BlockLogGet', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_BlockLogGet];
GO
CREATE PROCEDURE [dbo].[rasp_BlockLogGet]
    @IDNum int
AS
BEGIN
    SET NOCOUNT ON;
    SELECT CAST(0 AS int), CAST(0 AS int), CAST('' AS varchar(64)), GETDATE(), GETDATE() WHERE 1 = 0;
END
GO

IF OBJECT_ID(N'dbo.rasp_DormancyGetItemSET', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_DormancyGetItemSET];
GO
CREATE PROCEDURE [dbo].[rasp_DormancyGetItemSET]
    @IDNum     int,
    @ServerNum int = 0
AS
BEGIN
    SET NOCOUNT ON;
    IF EXISTS (SELECT 1 FROM dbo.tbl_DormancyAccount WHERE IDNum = @IDNum AND ServerNum = @ServerNum)
        UPDATE dbo.tbl_DormancyAccount
        SET DormancyGetItem = 1, DormancyDate = ISNULL(DormancyDate, GETDATE())
        WHERE IDNum = @IDNum AND ServerNum = @ServerNum;
    ELSE
        INSERT INTO dbo.tbl_DormancyAccount (IDNum, ServerNum, DormancyPoint, DormancyTime, DormancyGetItem, DormancyDate)
        VALUES (@IDNum, @ServerNum, 0, 0, 1, GETDATE());
END
GO

IF OBJECT_ID(N'dbo.rasp_DormancyPointGET', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_DormancyPointGET];
GO
CREATE PROCEDURE [dbo].[rasp_DormancyPointGET]
    @IDNum     int,
    @ServerNum int = 0,
    @Point     int = 0 OUTPUT,
    @Time      int = 0 OUTPUT
AS
BEGIN
    SET NOCOUNT ON;
    SET @Point = 0;
    SET @Time = 0;
    SELECT TOP 1 @Point = DormancyPoint, @Time = DormancyTime
    FROM dbo.tbl_DormancyAccount
    WHERE IDNum = @IDNum AND (@ServerNum = 0 OR ServerNum = @ServerNum)
    ORDER BY DormancyDate DESC;
    IF @@ROWCOUNT = 0
        SELECT TOP 1 @Point = DormancyPoint, @Time = DormancyTime
        FROM dbo.tbl_DormancyAccount WHERE IDNum = @IDNum ORDER BY DormancyDate DESC;
END
GO

IF OBJECT_ID(N'dbo.rasp_DormancyPointSET', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_DormancyPointSET];
GO
CREATE PROCEDURE [dbo].[rasp_DormancyPointSET]
    @IDNum     int,
    @ServerNum int = 0,
    @Point     int = 0,
    @Time      int = 0
AS
BEGIN
    SET NOCOUNT ON;
    IF EXISTS (SELECT 1 FROM dbo.tbl_DormancyAccount WHERE IDNum = @IDNum AND ServerNum = @ServerNum)
        UPDATE dbo.tbl_DormancyAccount
        SET DormancyPoint = CASE WHEN DormancyPoint + @Point < 0 THEN 0 ELSE DormancyPoint + @Point END,
            DormancyTime  = CASE WHEN @Time = -100 THEN DormancyTime ELSE @Time END
        WHERE IDNum = @IDNum AND ServerNum = @ServerNum;
    ELSE
        INSERT INTO dbo.tbl_DormancyAccount (IDNum, ServerNum, DormancyPoint, DormancyTime, DormancyGetItem, DormancyDate)
        VALUES (
            @IDNum, @ServerNum,
            CASE WHEN @Point < 0 THEN 0 ELSE @Point END,
            CASE WHEN @Time = -100 THEN 0 ELSE @Time END,
            0, GETDATE()
        );
END
GO

IF OBJECT_ID(N'dbo.rasp_DormancySET', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rasp_DormancySET];
GO
CREATE PROCEDURE [dbo].[rasp_DormancySET]
    @IDNum               int,
    @ResultDormancyState tinyint = 0 OUTPUT,
    @DormancyState       tinyint = 0
AS
BEGIN
    SET NOCOUNT ON;
    UPDATE dbo.tbl_Account SET DormancyState = @DormancyState WHERE IDNum = @IDNum;
    IF @DormancyState = 1
    BEGIN
        IF EXISTS (SELECT 1 FROM dbo.tbl_DormancyAccount WHERE IDNum = @IDNum)
            UPDATE dbo.tbl_DormancyAccount SET DormancyDate = ISNULL(DormancyDate, GETDATE()) WHERE IDNum = @IDNum;
        ELSE
            INSERT INTO dbo.tbl_DormancyAccount (IDNum, ServerNum, DormancyPoint, DormancyTime, DormancyGetItem, DormancyDate)
            VALUES (@IDNum, 100, 0, 0, 0, GETDATE());
    END
    SET @ResultDormancyState = @DormancyState;
END
GO

-- Seed initial local accounts if empty
IF NOT EXISTS (SELECT 1 FROM dbo.tbl_Account WHERE ID = 'admin')
    INSERT INTO dbo.tbl_Account (ID, UserPW, GameMasterLevel, Sex, AccountStatus, RealAge)
    VALUES ('admin', 'admin123', 120, 1, 0, 25);
GO
IF NOT EXISTS (SELECT 1 FROM dbo.tbl_Account WHERE ID = 'player1')
    INSERT INTO dbo.tbl_Account (ID, UserPW, GameMasterLevel, Sex, AccountStatus, RealAge)
    VALUES ('player1', 'player123', 0, 1, 0, 25);
GO
