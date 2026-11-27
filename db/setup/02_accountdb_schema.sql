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

    SELECT TOP 1
        @IDNum = IDNum, @StoredPW = UserPW, @GM = GameMasterLevel,
        @BlockMode = BlockMode, @BY = BlockYear, @BM = BlockMonth, @BD = BlockDay,
        @BH = BlockHour, @BMin = BlockMin, @BReason = BlockReason,
        @Already = AlreadyMakeChar, @ServerName = ServerName,
        @AccStatus = AccountStatus, @RealAge = RealAge
    FROM dbo.tbl_Account WHERE ID = @userid;

    IF @IDNum = -1 OR @StoredPW IS NULL OR @StoredPW <> @userpw
    BEGIN
        SELECT -1, 0, 0, 0, 0, 0, 0, 0, '', 0, '', 0, @userid, 25;
        RETURN;
    END

    IF @AccStatus = 1 AND @BlockMode = 0
        SET @BlockMode = 1;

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

    SELECT @FoundID, @GM, @Sex, @BlockMode, @BY, @BM, @BD, @BH, @BMin,
           @BReason, @AccStatus, @PlayTime, @Dormancy;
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

    SELECT @AttendanceDay = AttendanceDay, @MasterLevel = GameMasterLevel, @Country = Country,
           @ShowCountry = ShowCountry, @IP = ISNULL(LastIP, '127.0.0.1'),
           @ShowPuchikomi = ShowPuchikomi, @cr_date = RegDate
    FROM dbo.tbl_Account WHERE IDNum = @idnum;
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

-- Seed initial local accounts if empty
IF NOT EXISTS (SELECT 1 FROM dbo.tbl_Account WHERE ID = 'admin')
    INSERT INTO dbo.tbl_Account (ID, UserPW, GameMasterLevel, Sex, AccountStatus, RealAge)
    VALUES ('admin', 'admin123', 120, 1, 0, 25);
GO
IF NOT EXISTS (SELECT 1 FROM dbo.tbl_Account WHERE ID = 'player1')
    INSERT INTO dbo.tbl_Account (ID, UserPW, GameMasterLevel, Sex, AccountStatus, RealAge)
    VALUES ('player1', 'player123', 0, 1, 0, 25);
GO
