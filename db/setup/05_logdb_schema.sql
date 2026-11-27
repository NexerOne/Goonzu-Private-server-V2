USE [GameLog]
GO
IF NOT EXISTS (SELECT 1 FROM sys.schemas WHERE name = N'GZServer')
    EXEC(N'CREATE SCHEMA [GZServer] AUTHORIZATION [GZServer]');
GO
/****** 개체:  Table [dbo].[tbl_Login_Log]    스크립트 날짜: 02/22/2010 15:18:11 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_Login_Log](
	[Reg_date] [datetime] NOT NULL,
	[IDNum] [int] NULL,
	[Command] [varchar](50) NULL,
	[ID] [varchar](20) NULL,
	[Pass] [varchar](20) NULL,
	[IP] [varchar](15) NULL,
	[MacAddress] [varchar](20) NULL
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
CREATE CLUSTERED INDEX [IX_tbl_Login_Log] ON [dbo].[tbl_Login_Log] 
(
	[Reg_date] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, SORT_IN_TEMPDB = OFF, IGNORE_DUP_KEY = OFF, DROP_EXISTING = OFF, ONLINE = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
GO
/****** 개체:  Table [dbo].[tbl_hangame_char_move]    스크립트 날짜: 02/22/2010 15:19:02 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_hangame_char_move](
	[UserID] [varchar](20) NOT NULL,
	[FromServer] [varchar](50) NULL,
	[FromChar] [varchar](20) NULL,
	[ToServer] [varchar](50) NULL,
	[ToChar] [varchar](20) NULL,
 CONSTRAINT [PK_tbl_hangame_char_move] PRIMARY KEY CLUSTERED 
(
	[UserID] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_Log4_Template_Item]    스크립트 날짜: 02/22/2010 15:18:41 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_Log4_Template_Item](
	[reg_seq] [int] NOT NULL,
	[ItemUnique] [smallint] NULL,
	[ItemNum] [smallint] NULL,
	[ItemData] [binary](16) NULL,
	[DateYear] [tinyint] NULL,
	[DateMonth] [tinyint] NULL,
	[DateDay] [tinyint] NULL,
	[DateUseDay] [smallint] NULL,
	[MakerPersonID] [int] NULL,
	[ElementType] [tinyint] NULL,
	[ElementPower] [smallint] NULL,
	[SID] [int] NULL,
	[Palette] [smallint] NULL,
	[UseCrystalNum] [tinyint] NULL,
	[Crystal1_Type] [smallint] NULL,
	[Crystal1_Dur] [smallint] NULL,
	[Crystal1_MaxDur] [smallint] NULL,
	[Crystal1_Ability] [tinyint] NULL,
	[Crystal1_AbilityNum] [tinyint] NULL,
	[Crystal2_Type] [smallint] NULL,
	[Crystal2_Dur] [smallint] NULL,
	[Crystal2_MaxDur] [smallint] NULL,
	[Crystal2_Ability] [tinyint] NULL,
	[Crystal2_AbilityNum] [tinyint] NULL,
	[Crystal3_Type] [smallint] NULL,
	[Crystal3_Dur] [smallint] NULL,
	[Crystal3_MaxDur] [smallint] NULL,
	[Crystal3_Ability] [tinyint] NULL,
	[Crystal3_AbilityNum] [tinyint] NULL,
	[Crystal4_Type] [smallint] NULL,
	[Crystal4_Dur] [smallint] NULL,
	[Crystal4_MaxDur] [smallint] NULL,
	[Crystal4_Ability] [tinyint] NULL,
	[Crystal4_AbilityNum] [tinyint] NULL,
	[Crystal5_Type] [smallint] NULL,
	[Crystal5_Dur] [smallint] NULL,
	[Crystal5_MaxDur] [smallint] NULL,
	[Crystal5_Ability] [tinyint] NULL,
	[Crystal5_AbilityNum] [tinyint] NULL,
 CONSTRAINT [PK_tbl_Log4_Template_Item] PRIMARY KEY CLUSTERED 
(
	[reg_seq] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_hangame_event]    스크립트 날짜: 02/22/2010 15:19:00 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_hangame_event](
	[EventID] [int] NOT NULL,
	[Comment] [varchar](500) NULL,
 CONSTRAINT [PK_tbl_hangame_event] PRIMARY KEY CLUSTERED 
(
	[EventID] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_Log4_Template_Health]    스크립트 날짜: 02/22/2010 15:18:45 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
CREATE TABLE [dbo].[tbl_Log4_Template_Health](
	[reg_seq] [int] NOT NULL,
	[Hungry] [smallint] NULL,
	[InnerOrg1] [tinyint] NULL,
	[InnerOrg2] [tinyint] NULL,
	[InnerOrg3] [tinyint] NULL,
	[InnerOrg4] [tinyint] NULL,
	[Org1Disease] [tinyint] NULL,
	[Org2Disease] [tinyint] NULL,
	[Org3Disease] [tinyint] NULL,
	[Org4Disease] [tinyint] NULL,
	[HealthPoint] [tinyint] NULL,
 CONSTRAINT [PK_tbl_Log4_Template_Health] PRIMARY KEY CLUSTERED 
(
	[reg_seq] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
/****** 개체:  Table [dbo].[tbl_Log4_Template_Main]    스크립트 날짜: 02/22/2010 15:18:28 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_Log4_Template_Main](
	[reg_seq] [int] IDENTITY(1,1) NOT NULL,
	[cdate] [datetime] NOT NULL,
	[IP] [varchar](15) NULL,
	[CommandType] [smallint] NULL,
	[CommandIndex] [smallint] NULL,
	[Reason] [tinyint] NULL,
	[IDNum] [int] NULL,
	[PersonID] [int] NULL,
	[Level] [int] NULL,
	[Exp] [bigint] NULL,
	[Money] [bigint] NULL,
	[MoneySum] [bigint] NULL,
	[ItemSum] [int] NULL,
	[MonKind] [int] NULL,
	[TargetPersonID] [int] NULL,
	[VillageUnique] [int] NULL,
	[NpcKind] [smallint] NULL,
	[RPPoint] [int] NULL,
	[FameExp] [int] NULL,
 CONSTRAINT [PK_tbl_Log4_Template_Main] PRIMARY KEY CLUSTERED 
(
	[reg_seq] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_PlaySecond]    스크립트 날짜: 02/22/2010 15:18:07 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_PlaySecond](
	[reg_date] [smalldatetime] NOT NULL,
	[ServerName] [varchar](50) NOT NULL,
	[ID] [varchar](50) NOT NULL,
	[PersonID] [int] NOT NULL,
	[PlaySecond] [int] NOT NULL,
 CONSTRAINT [PK_tbl_PlaySecond] PRIMARY KEY CLUSTERED 
(
	[reg_date] ASC,
	[ServerName] ASC,
	[ID] ASC,
	[PersonID] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_Log4_Template_Param]    스크립트 날짜: 02/22/2010 15:18:22 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_Log4_Template_Param](
	[reg_seq] [int] NOT NULL,
	[Param1] [sql_variant] NULL,
	[Param2] [sql_variant] NULL,
	[Param3] [sql_variant] NULL,
	[Param4] [sql_variant] NULL,
	[Param5] [sql_variant] NULL,
	[CharParam1] [varchar](50) NULL,
	[CharParam2] [varchar](50) NULL,
 CONSTRAINT [PK_tbl_Log4_Template_Param] PRIMARY KEY CLUSTERED 
(
	[reg_seq] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_Command]    스크립트 날짜: 02/22/2010 15:19:14 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_Command](
	[CommandIndex] [int] IDENTITY(1,1) NOT NULL,
	[Command] [varchar](50) NOT NULL,
 CONSTRAINT [PK_tbl_Command] PRIMARY KEY CLUSTERED 
(
	[CommandIndex] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
CREATE NONCLUSTERED INDEX [IX_tbl_Command] ON [dbo].[tbl_Command] 
(
	[Command] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, SORT_IN_TEMPDB = OFF, IGNORE_DUP_KEY = OFF, DROP_EXISTING = OFF, ONLINE = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
GO
/****** 개체:  Table [dbo].[tbl_Log4_Template_Summon]    스크립트 날짜: 02/22/2010 15:18:19 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_Log4_Template_Summon](
	[reg_seq] [int] NOT NULL,
	[SummonIndex] [int] NULL,
	[SummonKind] [smallint] NULL,
	[SummonName] [varchar](12) NULL,
	[SummonStatus] [tinyint] NULL,
	[SummonAttackType] [tinyint] NULL,
	[SummonIdentity] [tinyint] NULL,
	[SummonStr] [int] NULL,
	[SummonDex] [int] NULL,
	[SummonVit] [int] NULL,
	[SummonMag] [int] NULL,
	[SummonLuk] [int] NULL,
	[SummonExp] [bigint] NULL,
	[SummonLevel] [smallint] NULL,
	[SummonBonus] [smallint] NULL,
	[SummonLife] [int] NULL,
	[SummonMana] [int] NULL,
	[Scroll1Unique] [smallint] NULL,
	[Scroll1Percent] [smallint] NULL,
	[Scroll2Unique] [smallint] NULL,
	[Scroll2Percent] [smallint] NULL,
	[TakeInMinute] [int] NULL,
 CONSTRAINT [PK_tbl_Log4_Template_Summon] PRIMARY KEY CLUSTERED 
(
	[reg_seq] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_hangame_spc]    스크립트 날짜: 02/22/2010 15:18:52 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_hangame_spc](
	[SERVERID] [varchar](20) NOT NULL,
	[GAMEID] [varchar](20) NOT NULL,
	[USERID] [varchar](20) NOT NULL,
	[CHARID] [varchar](20) NOT NULL,
	[LOGINDATE] [datetime] NOT NULL,
	[LOGOUTDATE] [datetime] NOT NULL,
	[IP] [varchar](20) NOT NULL,
	[CRMCODE] [varchar](15) NOT NULL,
	[LV_LOGIN] [bigint] NOT NULL,
	[LV_LOGOUT] [bigint] NOT NULL,
	[STAYTIME] [bigint] NOT NULL,
	[PLAYTIME] [bigint] NOT NULL,
	[MATCHCNT] [bigint] NOT NULL,
	[WINCNT] [bigint] NOT NULL,
	[DEFEATCNT] [bigint] NOT NULL,
	[DRAWCNT] [bigint] NOT NULL,
	[GAMEMONEY1] [bigint] NOT NULL,
	[GAMEMONEY2] [bigint] NOT NULL,
	[GRADE] [char](1) NOT NULL,
 CONSTRAINT [PK_tbl_hangame_spc] PRIMARY KEY NONCLUSTERED 
(
	[SERVERID] ASC,
	[GAMEID] ASC,
	[USERID] ASC,
	[LOGINDATE] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_Account]    스크립트 날짜: 02/22/2010 15:19:15 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_Account](
	[UserID] [varchar](50) NOT NULL,
	[PW] [varchar](50) NOT NULL,
 CONSTRAINT [PK_tbl_Account] PRIMARY KEY CLUSTERED 
(
	[UserID] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  UserDefinedFunction [dbo].[rf_PickupNumber]    스크립트 날짜: 02/22/2010 15:19:15 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
CREATE      FUNCTION [dbo].[rf_PickupNumber]
(
	@String varchar(4000)
,	@Begin varchar(512)
,	@End varchar(512)
,	@Start int = 0
)
returns bigint
AS
BEGIN
	declare @startindex int
	declare @endindex int
	set @startindex = charindex(@Begin, @String, @start) + len(@Begin)
	if @End is NULL or len(@End) = 0
		set @endindex = len(@string)
	else
		set @endindex = charindex(@End, @String, @StartIndex) - @startindex
	
	return convert(bigint, substring( @String, @startindex, @endindex ))
END
GO
/****** 개체:  StoredProcedure [dbo].[rsp_DropGameLogTable]    스크립트 날짜: 02/22/2010 15:17:54 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명 	: rsp_DropGameLogTable
	작성자 		: 한동희
	작성일		:
	설명 		: 게임 로그 테이블을 삭제한다.
	수정		:
		2009-03-24 11:42 / 한동희 / 삭제할 테이블명 변경
=============================================================================*/
CREATE PROCEDURE [dbo].[rsp_DropGameLogTable]
	@LimitPercent	tinyint
AS
SET NOCOUNT ON

DECLARE
	@UsedPercent	tinyint
,	@TableName		varchar(512)

CREATE TABLE #Imsi
(
	Fileid		int
,	FileGroup	int
,	TotalExtents	int
,	UsedExtents	int
,	Name		varchar(512)
,	FileName	varchar(512)
)
INSERT #imsi EXECUTE ('DBCC SHOWFILESTATS')

SELECT @UsedPercent = SUM(USEDEXTENTS) * 100 / SUM(TOTALEXTENTS) FROM #imsi


IF @UsedPercent > @LimitPercent
begin
	-- 가장 오래된 날자를 구한다
	DECLARE @OldDate varchar(8)

	SELECT TOP 1 @OldDate = OldDate
		FROM (
				SELECT OldDate = right(table_name,8) FROM information_schema.tables WHERE table_name like 'goonzu_log%'
			) a ORDER BY OldDate

	-- 테이블삭제 커서
	DECLARE cur_DropTable CURSOR
	FOR
		SELECT table_name FROM information_schema.tables WHERE table_name LIKE 'goonzu_log%' and table_name like '%'+@OldDate+'%'

	open cur_DropTable

	fetch next from cur_DropTable into @TableName
	while @@fetch_status = 0
	begin
		EXECUTE ('DROP TABLE ' + @TableName)
		print 'Drop ' + @TableName
		fetch next from cur_DropTable into @TableName
	end
	close cur_DropTable
	deallocate cur_DropTable
end
GO
/****** 개체:  StoredProcedure [dbo].[rasp_MakeLogTable4]    스크립트 날짜: 02/22/2010 15:17:47 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_MakeLogTable4
	작성자 		: 한동희
	작성일		: 2009.01.22 04:28
	설명 		: 로그 테이블을 만든다.
	수정		:
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_MakeLogTable4]
	@TableName	sysname
,	@DateName	sysname
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE @SQL nvarchar(2000)

-- 로그테이블이 없으면 새로 만든다.
IF NOT EXISTS (SELECT * FROM sysobjects where name = @TableName + '_Main' + @DateName)
begin
	SET @SQL = 'SELECT * INTO dbo.' + @TableName + '_Main' + @DateName + ' FROM dbo.tbl_Log4_Template_Main'
	EXEC sp_executesql @SQL
	SET @SQL = 'ALTER TABLE dbo.' + @TableName + '_Main ADD CONSTRAINT PK_' + @TableName + '_Main PRIMARY KEY CLUSTERED ( reg_seq ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
	SET @SQL = 'CREATE NONCLUSTERED INDEX IX_Table_' + @TableName + '_Main_Command ON dbo.' + @TableName + '_Main ( CommandType, CommandIndex ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
	SET @SQL = 'CREATE NONCLUSTERED INDEX IX_Table_' + @TableName + '_Main_PersonID ON dbo.' + @TableName + '_Main ( PersonID ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
	SET @SQL = 'CREATE NONCLUSTERED INDEX IX_Table_' + @TableName + '_Main_TargetPersonID ON dbo.' + @TableName + '_Main ( TargetPersonID ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
end

IF NOT EXISTS (SELECT * FROM sysobjects where name = @TableName + '_Item' + @DateName)
begin
	SET @SQL = 'SELECT * INTO dbo.' + @TableName + '_Item' + @DateName + ' FROM dbo.tbl_Log4_Template_Item'
	EXEC sp_executesql @SQL
	SET @SQL = 'ALTER TABLE dbo.' + @TableName + '_Item ADD CONSTRAINT PK_' + @TableName + '_Item PRIMARY KEY CLUSTERED ( reg_seq ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
	SET @SQL = 'CREATE NONCLUSTERED INDEX IX_Table_' + @TableName + '_Item_ItemUnique ON dbo.' + @TableName + '_Item ( ItemUnique ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
	SET @SQL = 'CREATE NONCLUSTERED INDEX IX_Table_' + @TableName + '_Item_SID ON dbo.' + @TableName + '_Item ( SID ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
end

IF NOT EXISTS (SELECT * FROM sysobjects where name = @TableName + '_Summon' + @DateName)
begin
	SET @SQL = 'SELECT * INTO dbo.' + @TableName + '_Summon' + @DateName + ' FROM dbo.tbl_Log4_Template_Summon'
	EXEC sp_executesql @SQL
	SET @SQL = 'ALTER TABLE dbo.' + @TableName + '_Summon ADD CONSTRAINT PK_' + @TableName + '_Summon PRIMARY KEY CLUSTERED ( reg_seq ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
	SET @SQL = 'CREATE NONCLUSTERED INDEX IX_Table_' + @TableName + '_Summon_SummonID ON dbo.' + @TableName + '_Summon ( SummonIndex ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
end

IF NOT EXISTS (SELECT * FROM sysobjects where name = @TableName + '_Health' + @DateName)
begin
	SET @SQL = 'SELECT * INTO dbo.' + @TableName + '_Health' + @DateName + ' FROM dbo.tbl_Log4_Template_Health'
	EXEC sp_executesql @SQL
	SET @SQL = 'ALTER TABLE dbo.' + @TableName + '_Health ADD CONSTRAINT PK_' + @TableName + '_Health PRIMARY KEY CLUSTERED ( reg_seq ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
end

IF NOT EXISTS (SELECT * FROM sysobjects where name = @TableName + '_Param' + @DateName)
begin
	SET @SQL = 'SELECT * INTO dbo.' + @TableName + '_Param' + @DateName + ' FROM dbo.tbl_Log4_Template_Param'
	EXEC sp_executesql @SQL
	SET @SQL = 'ALTER TABLE dbo.' + @TableName + '_Param ADD CONSTRAINT PK_' + @TableName + '_Param PRIMARY KEY CLUSTERED ( reg_seq ) ON [PRIMARY]'
	EXEC sp_executesql @SQL
end
GO
/****** 개체:  StoredProcedure [dbo].[rsp_PersonalLog4]    스크립트 날짜: 02/22/2010 15:18:03 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	함수명		: rsp_PersonalLog4
	작성자 		: 한동희
	작성일		: 2009.01.22 04:29
	설명 		: 로그정보를 얻는다.
	수정 		:
		2009.04.13 12:11 / 한동희 / 언어에 따라서 년월일 인식방법이 다르므로 us_english로 통일
		2009.07.20 15:40 / 한동희 / IP, 계정명으로 검색기능 추가.
=============================================================================*/
CREATE PROCEDURE [dbo].[rsp_PersonalLog4]
	@LoginID		varchar(50)
,	@LoginPW		varchar(50)
,	@ServerName		varchar(16)
,	@PersonName		varchar(20)
,	@ItemUnique		smallint
,	@ItemSID		int
,	@StartDate		varchar(24)
,	@EndDate		varchar(24)
,	@CommandType	tinyint
,	@CommandIndex	tinyint
,	@DeepSearch		varchar(2048)
,	@IP				varchar(50)
,	@UserID			varchar(50)
AS
SET NOCOUNT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED
SET LANGUAGE US_ENGLISH

DECLARE
	@ErrCode		int
,	@PersonID		int
,	@IDNum			int
,	@SQL_PersonID	nvarchar(512)
,	@TableName 		varchar(50)
,	@RealPW			varchar(50)
,	@GetDate		varchar(50)
,	@SQL			nvarchar(4000)

SET @ErrCode	= 0
SET @RealPW	= NULL

-- 계정 비교
/*
SELECT @RealPW = [PW] FROM [dbo].[tbl_Account] WHERE [UserID] = @LoginID
IF @RealPW = @LoginPW
begin
	SELECT 1
end
ELSE IF @RealPW IS NULL
begin
	SELECT -1
	RETURN
end
ELSE
begin
	SELECT -2
	RETURN
end
*/
SELECT 1

SET @ServerName = LTRIM(RTRIM(@ServerName))
SET @PersonName = LTRIM(RTRIM(@PersonName))
SET @StartDate = LTRIM(RTRIM(@StartDate))
SET @EndDate = LTRIM(RTRIM(@EndDate))
SET @GetDate = '_' + CONVERT(nvarchar(20), CONVERT(datetime, @StartDate), 112)
SET @TableName = 'goonzu_Log4_' + @ServerName

SET @SQL = N'SELECT TOP 1048576 '
SET @SQL = @SQL + N'
[cdate]
,[IP]
,[CommandType]
,[CommandIndex]
,[Reason]
,[IDNum]
, CASE [PersonID] WHEN 0 THEN '''' ELSE (SELECT b.[PersonName] FROM tbl_PersonName_' + @Servername + ' b WHERE b.[PersonID] = a.[PersonID]) END as PersonName
, [PersonID]
,[Level]
,[Exp]
,[Money]
,[MoneySum]
,[ItemUnique]
,[ItemNum]
,[ItemData]
,[DateYear]
,[DateMonth]
,[DateDay]
,[DateUseDay]
,[MakerPersonID]
,[ElementType]
,[ElementPower]
,[SID]
,[Palette]
,[UseCrystalNum]
,[Crystal1_Type]
,[Crystal1_Dur]
,[Crystal1_MaxDur]
,[Crystal1_Ability]
,[Crystal1_AbilityNum]
,[Crystal2_Type]
,[Crystal2_Dur]
,[Crystal2_MaxDur]
,[Crystal2_Ability]
,[Crystal2_AbilityNum]
,[Crystal3_Type]
,[Crystal3_Dur]
,[Crystal3_MaxDur]
,[Crystal3_Ability]
,[Crystal3_AbilityNum]
,[Crystal4_Type]
,[Crystal4_Dur]
,[Crystal4_MaxDur]
,[Crystal4_Ability]
,[Crystal4_AbilityNum]
,[Crystal5_Type]
,[Crystal5_Dur]
,[Crystal5_MaxDur]
,[Crystal5_Ability]
,[Crystal5_AbilityNum]
,[ItemSum]
,[SummonIndex]
,[SummonKind]
,[SummonName]
,[SummonStatus]
,[SummonAttackType]
,[SummonIdentity]
,[SummonStr]
,[SummonDex]
,[SummonVit]
,[SummonMag]
,[SummonLuk]
,[SummonExp]
,[SummonLevel]
,[SummonBonus]
,[SummonLife]
,[SummonMana]
,[Scroll1Unique]
,[Scroll1Percent]
,[Scroll2Unique]
,[Scroll2Percent]
,[TakeInMinute]
,[MonKind]
, CASE [TargetPersonID] WHEN 0 THEN '''' ELSE (SELECT c.[PersonName] FROM tbl_PersonName_' + @Servername + ' c WHERE c.[PersonID] = a.[TargetPersonID]) END as TargetPersonName
, [TargetPersonID]
,[VillageUnique]
,[NpcKind]
,[Hungry]
,[InnerOrg1]
,[InnerOrg2]
,[InnerOrg3]
,[InnerOrg4]
,[Org1Disease]
,[Org2Disease]
,[Org3Disease]
,[Org4Disease]
,[HealthPoint]
,[RPPoint]
,[FameExp]
,CONVERT(bigint,[Param1])
,CONVERT(bigint,[Param2])
,CONVERT(bigint,[Param3])
,CONVERT(bigint,[Param4])
,CONVERT(bigint,[Param5])
,[CharParam1]
,[CharParam2]
'
SET @SQL = @SQL + N' FROM ' + @TableName + '_Main' + @GetDate + N' a WITH(NOLOCK) 
LEFT OUTER JOIN ' + @TableName + '_Item' + @GetDate + N' b WITH(NOLOCK) ON a.reg_seq = b.reg_seq
LEFT OUTER JOIN ' + @TableName + '_Summon' + @GetDate + N' c WITH(NOLOCK) ON a.reg_seq = c.reg_seq
LEFT OUTER JOIN ' + @TableName + '_Health' + @GetDate + N' d WITH(NOLOCK) ON a.reg_seq = d.reg_seq
LEFT OUTER JOIN ' + @TableName + '_Param' + @GetDate + N' e WITH(NOLOCK) ON a.reg_seq = e.reg_seq
WHERE cdate >= ''' + @StartDate + N''' and cdate <= ''' + @EndDate + N''''

-- 이름이 들어온 경우
IF @PersonName IS NOT NULL and len(RTRIM(LTRIM(@PersonName))) > 0
begin
	SET @SQL_PersonID = N'select @PersonID = PersonID from tbl_PersonName_' + @ServerName + N' where PersonName = @PersonName'
	EXEC sp_executesql @SQL_PersonID, N'@PersonName varchar(20), @PersonID int OUTPUT', @PersonName, @PersonID OUTPUT
	SET @PersonID = ISNULL(@PersonID, 0)
	IF @PersonID = 0
	begin
		-- 찾는 이름이 존재하지 않으면 리턴
		RETURN
	end
	SET @SQL = @SQL + ' and (PersonID = ' + convert(varchar(20), @PersonID) + ' or TargetPersonID = ' + convert(varchar(20), @PersonID) + ')'
end

-- 아이템이 들어온 경우
IF @ItemUnique is not null and @ItemUnique > 0
	SET @SQL = @SQL + ' and ItemUnique =  ' + convert(varchar(20), @ItemUnique)

-- SID 들어온 경우
IF @ItemSID is not null and @ItemSID > 0
	SET @SQL = @SQL + ' and SID =  ' + convert(varchar(20), @ItemSID)

-- CommandType
IF @CommandType is not null and @CommandType > 0
begin
	SET @SQL = @SQL + 'and CommandType = ' + convert(varchar(20), @CommandType)

	-- CommandIndex
	IF @CommandIndex is not null and @CommandIndex > 0
	begin
		SET @SQL = @SQL +  + ' and CommandIndex = ' + convert(varchar(20), @CommandIndex)
	end
end

-- IP가 들어온 경우
IF @IP IS NOT NULL and LEN(RTRIM(LTRIM(@IP))) > 0
begin
	SET @SQL = @SQL + ' and IP = ''' + @IP + ''''
end

print @UserID
-- UserID가 들어온 경우
IF @UserID IS NOT NULL and LEN(RTRIM(LTRIM(@UserID))) > 0
begin
	SELECT @IDNum = IDNum FROM GZAccountDB.dbo.tbl_Account WHERE ID = @UserID
	SET @SQL = @SQL + ' and IDNum = ' + convert(varchar(50), @IDNum)
end

-- 상세검색값이 들어온 경우
IF @DeepSearch IS NOT NULL and LEN(RTRIM(LTRIM(@DeepSearch))) > 0
begin
	SET @SQL = @SQL + ' and ' + @DeepSearch
end

SET @SQL = @SQL  + ' ORDER BY a.reg_seq'


EXEC sp_executesql @SQL
GO
/****** 개체:  StoredProcedure [dbo].[rasp_MakePersonNameProcedure]    스크립트 날짜: 02/22/2010 15:17:47 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_MakePersonNameProcedure
	작성자 		: 한동희
	작성일		: 2007.10.10 17:56
	최종수정자	: 한동희
	최종수정일 	: 2007.10.19 15:27
	설명 		: PersonName 참조 프로시져를 생성한다.
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_MakePersonNameProcedure]
	@ProcedureName	sysname
,	@TableName		sysname
AS
SET NOCOUNT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE
	@CreateSPQuery	nvarchar(4000)

SET @CreateSPQuery =
		N'CREATE PROCEDURE [dbo].[' + @ProcedureName + ']
			@PersonID	int
		,	@PersonName	varchar(20)
		AS
		SET NOCOUNT ON
		SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED
		DECLARE @Name varchar(20)
		SELECT @Name = [PersonName] FROM dbo.' + @TableName + ' WHERE [PersonID] = @PersonID
		IF @Name = @PersonName
		begin
			RETURN
		end
		IF @Name IS NULL
		begin
		INSERT dbo.' + @TableName + ' values (@PersonID, @PersonName)
		end
		ELSE
		begin
			UPDATE dbo.' + @TableName + ' set PersonName = @PersonName WHERE [PersonID] = @PersonID
		end'
EXEC sp_executesql @CreateSPQuery
GO
/****** 개체:  StoredProcedure [dbo].[rasp_MakePersonNameTable]    스크립트 날짜: 02/22/2010 15:17:48 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_MakePersonNameTable
	작성자 		: 한동희
	작성일		: 2007.10.10 15:49
	최종수정자	: 한동희
	최종수정일 	: 2007.10.19 15:49
	설명 		: PersonName 참조 테이블을 생성한다.
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_MakePersonNameTable]
	@TableName	sysname
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE
	@CreateTableQuery		nvarchar(4000)
,	@CreateIndexQuery		nvarchar(4000)

SET @CreateTableQuery = N'
						CREATE TABLE dbo.' + @TableName + N'
							(
							PersonID int PRIMARY KEY NOT NULL,
							PersonName varchar(20) NOT NULL
							) ON [PRIMARY]
						'
SET @CreateIndexQuery = N'
						CREATE NONCLUSTERED INDEX IX_' + @TableName + N' ON dbo.' + @TableName + N'
							(
							PersonName
							) ON [PRIMARY]
							'
EXEC sp_executesql @CreateTableQuery
EXEC sp_executesql @CreateIndexQuery
GO
/****** 개체:  Table [dbo].[tbl_PersonName_GoonzuSpecial01]    스크립트 날짜: 02/22/2010 15:18:09 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_PersonName_GoonzuSpecial01](
	[PersonID] [int] NOT NULL,
	[PersonName] [varchar](20) NOT NULL,
PRIMARY KEY CLUSTERED 
(
	[PersonID] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
CREATE NONCLUSTERED INDEX [IX_tbl_PersonName_GoonzuSpecial01] ON [dbo].[tbl_PersonName_GoonzuSpecial01] 
(
	[PersonName] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, SORT_IN_TEMPDB = OFF, IGNORE_DUP_KEY = OFF, DROP_EXISTING = OFF, ONLINE = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
GO
/****** 개체:  Table [dbo].[tbl_coupon_master]    스크립트 날짜: 02/22/2010 15:19:06 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
CREATE TABLE [dbo].[tbl_coupon_master](
	[seq] [int] NOT NULL,
	[title] [nvarchar](200) NOT NULL,
	[total_coupon_cnt] [bigint] NULL,
	[reg_limit_dt] [smalldatetime] NOT NULL,
	[use_limit_dt] [smalldatetime] NOT NULL,
	[reg_dt] [smalldatetime] NOT NULL,
	[comment] [nvarchar](200) NULL,
	[in_out] [bit] NOT NULL,
PRIMARY KEY CLUSTERED 
(
	[seq] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
/****** 개체:  Table [dbo].[tbl_QuestStartCount]    스크립트 날짜: 02/22/2010 15:18:05 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_QuestStartCount](
	[UserID] [varchar](20) NOT NULL,
	[QuestType] [int] NOT NULL,
	[QuestStartCount] [int] NOT NULL CONSTRAINT [DF_tbl_QuestHappyBeanCount_QuestStartCount]  DEFAULT ((0)),
 CONSTRAINT [PK_tbl_QuestHappyBeanCount] PRIMARY KEY NONCLUSTERED 
(
	[UserID] ASC,
	[QuestType] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_hangame_event_data]    스크립트 날짜: 02/22/2010 15:18:57 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_hangame_event_data](
	[reg_seq] [int] IDENTITY(1,1) NOT NULL,
	[reg_date] [datetime] NOT NULL CONSTRAINT [DF_tbl_hangame_event_data_reg_date]  DEFAULT (getdate()),
	[EventID] [int] NOT NULL,
	[UserID] [varchar](20) NULL,
	[ServerName] [varchar](50) NULL,
	[CharName] [varchar](20) NULL,
 CONSTRAINT [PK_tbl_hangame_event_data] PRIMARY KEY CLUSTERED 
(
	[reg_seq] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
CREATE NONCLUSTERED INDEX [IX_tbl_hangame_event_data] ON [dbo].[tbl_hangame_event_data] 
(
	[UserID] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, SORT_IN_TEMPDB = OFF, IGNORE_DUP_KEY = OFF, DROP_EXISTING = OFF, ONLINE = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
GO
/****** 개체:  Table [dbo].[tbl_hangame_event_count]    스크립트 날짜: 02/22/2010 15:18:59 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_hangame_event_count](
	[EventID] [int] NOT NULL,
	[CountID] [int] NOT NULL,
	[Count] [int] NOT NULL,
	[Comment] [varchar](500) NOT NULL,
 CONSTRAINT [PK_tbl_hangame_event_count] PRIMARY KEY CLUSTERED 
(
	[EventID] ASC,
	[CountID] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_coupon_list]    스크립트 날짜: 02/22/2010 15:19:11 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_coupon_list](
	[seq] [int] NOT NULL,
	[coupon_type] [tinyint] NOT NULL,
	[coupon_str] [varchar](30) NOT NULL,
	[server_no] [tinyint] NULL,
	[account_id] [varchar](20) NULL,
	[char_name] [varchar](20) NULL,
	[status] [int] NULL,
	[reg_dt] [smalldatetime] NULL,
	[use_dt] [smalldatetime] NULL,
	[cr_dt] [smalldatetime] NULL,
PRIMARY KEY CLUSTERED 
(
	[seq] ASC,
	[coupon_type] ASC,
	[coupon_str] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
CREATE NONCLUSTERED INDEX [ix_tbl_coupon_list] ON [dbo].[tbl_coupon_list] 
(
	[account_id] ASC,
	[server_no] ASC,
	[char_name] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, SORT_IN_TEMPDB = OFF, IGNORE_DUP_KEY = OFF, DROP_EXISTING = OFF, ONLINE = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
GO
/****** 개체:  Table [dbo].[tbl_coupon_item_list]    스크립트 날짜: 02/22/2010 15:19:12 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
CREATE TABLE [dbo].[tbl_coupon_item_list](
	[seq] [int] NOT NULL,
	[coupon_type] [tinyint] NOT NULL,
	[product_seq] [int] NOT NULL,
PRIMARY KEY CLUSTERED 
(
	[seq] ASC,
	[coupon_type] ASC,
	[product_seq] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
/****** 개체:  Table [dbo].[tbl_hangame_event_data_status]    스크립트 날짜: 02/22/2010 15:18:54 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
SET ANSI_PADDING ON
GO
CREATE TABLE [dbo].[tbl_hangame_event_data_status](
	[reg_seq] [int] NOT NULL,
	[StatusID] [int] NOT NULL,
	[Status] [varchar](50) NULL,
 CONSTRAINT [PK_tbl_hangame_event_data_status] PRIMARY KEY CLUSTERED 
(
	[reg_seq] ASC,
	[StatusID] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
SET ANSI_PADDING OFF
GO
/****** 개체:  Table [dbo].[tbl_coupon_type]    스크립트 날짜: 02/22/2010 15:19:03 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
CREATE TABLE [dbo].[tbl_coupon_type](
	[seq] [int] NOT NULL,
	[coupon_type] [tinyint] NOT NULL,
	[comment] [nvarchar](200) NULL,
PRIMARY KEY CLUSTERED 
(
	[seq] ASC,
	[coupon_type] ASC
)WITH (PAD_INDEX  = OFF, STATISTICS_NORECOMPUTE  = OFF, IGNORE_DUP_KEY = OFF, ALLOW_ROW_LOCKS  = ON, ALLOW_PAGE_LOCKS  = ON) ON [PRIMARY]
) ON [PRIMARY]
GO
/****** 개체:  StoredProcedure [dbo].[rsp_SetLog_Login]    스크립트 날짜: 02/22/2010 15:18:04 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
CREATE PROCEDURE [dbo].[rsp_SetLog_Login]
	@IDNum		int
,	@Command	varchar(50)
,	@ID			varchar(20)
,	@pass		varchar(20)
,	@IP			varchar(20)
,	@MacAddress	varchar(20)
AS

SET NOCOUNT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

INSERT tbl_Login_Log (Reg_date, IDNum, Command, [ID], Pass, IP, MacAddress)
	VALUES ( GETDATE(), @IDNum, @Command, @ID, @Pass, @IP, @MacAddress )
GO
/****** 개체:  StoredProcedure [dbo].[rasp_SetLog_Login]    스크립트 날짜: 02/22/2010 15:17:53 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
CREATE PROCEDURE [dbo].[rasp_SetLog_Login]
	@IDNum		int
,	@Command	varchar(50)
,	@ID			varchar(20)
,	@pass		varchar(20)
,	@IP			varchar(20)
,	@MacAddress	varchar(20)
AS

SET NOCOUNT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

INSERT tbl_Login_Log (Reg_date, IDNum, Command, [ID], Pass, IP, MacAddress)
	VALUES ( GETDATE(), @IDNum, @Command, @ID, @Pass, @IP, @MacAddress )
GO
/****** 개체:  StoredProcedure [dbo].[rasp_PlaySecondSet]    스크립트 날짜: 02/22/2010 15:17:52 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명 	: rasp_PlaySecondSet
	작성자 		: 한동희
	작성일 		: 2008.08.01 16:49
	설명 		: 플레이시간을 저장한다.
	수정		:
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_PlaySecondSet]
	@reg_date	smalldatetime
,	@ServerName	varchar(50)
,	@ID			varchar(50)
,	@PersonID	int
,	@PlaySecond	int
AS
SET NOCOUNT ON
SET XACT_ABORT ON

-- 일일 플레이시간 기록
UPDATE dbo.tbl_PlaySecond SET PlaySecond = PlaySecond + @PlaySecond WHERE reg_date = @reg_date and ServerName = @ServerName and ID = @ID and PersonID = @PersonID
IF @@ROWCOUNT = 0
begin
	INSERT dbo.tbl_PlaySecond (reg_date, ServerName, ID, PersonID, PlaySecond) VALUES (@reg_date, @ServerName, @ID, @PersonID, @PlaySecond)
end
GO
/****** 개체:  StoredProcedure [dbo].[rsp_PCRoom_Log]    스크립트 날짜: 02/22/2010 15:18:02 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rsp_PCRoom_Log
	작성자 		: 한동희
	작성일		: 2007.07.16 17:48
	최종수정자	: 한동희
	최종수정일 	: 2007.07.16 17:48
	설명 		: PC방 로그
=============================================================================*/
CREATE PROCEDURE [dbo].[rsp_PCRoom_Log]
	@ServerID		varchar(20)
,	@GameID			varchar(20)
,	@AccountID		varchar(20)
,	@CharName		varchar(20)
,	@LoginTime		datetime
,	@LogoutTime		datetime
,	@IP				varchar(64)
,	@CRMcode		varchar(16)
,	@Level_LogIn	int
,	@Level_LogOut	int
,	@PlayMinute		int
,	@GameMoney		bigint
,	@PCRoomGrade	char(1)
AS
SET NOCOUNT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

INSERT [dbo].[tbl_hangame_spc] ( SERVERID, GAMEID, USERID, CHARID, LOGINDATE, LOGOUTDATE, IP, CRMCODE, LV_LOGIN, LV_LOGOUT, STAYTIME, PLAYTIME, MATCHCNT, WINCNT, DEFEATCNT, DRAWCNT, GAMEMONEY1, GAMEMONEY2, GRADE )
	VALUES ( @ServerID, @GameID, @AccountID, @CharName, @LoginTime, @LogoutTime, @IP, @CRMcode, @Level_LogIn, @Level_LogOut, @PlayMinute, @PlayMinute, 0, 0, 0, 0, 0, @GameMoney, @PCRoomGrade )
GO
/****** 개체:  StoredProcedure [dbo].[rasp_NHNEventNowCom]    스크립트 날짜: 02/22/2010 15:17:49 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_NHNEventNowCom
	작성자 		: 한동희
	작성일		: 2007.12.21 14:36
	최종수정자	: 한동희
	최종수정일 	: 2007.12.21 14:36
	설명 		: 나우콤이벤트
				@Para : 1 - 신규가입
				        2 - 10렙달성
				        3 - 스승설정
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_NHNEventNowCom]
	@UserID		varchar(20)
,	@ServerName	varchar(50)
,	@CharName	varchar(20)
,	@Para		int
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE
	@ErrCode		int
,	@Result			int
,	@server_no		tinyint
,	@coupon_type	tinyint
,	@coupon_str		varchar(30)
,	@EventSeq		int

SET @ErrCode	= 0
SET @Result		= 0

SET @EventSeq = 3

-- @ServerName이 100,200,300.. 으로 입력되므로 뒤에 두자리를 자른다.
SET @server_no = CONVERT(tinyint, CONVERT(int, @ServerName) / 100)

-- coupon_type은 신규가입/10랩달성시 1, 스승설정시 2
SET @coupon_type = CASE @Para WHEN 1 THEN 1 WHEN 2 THEN 1 WHEN 3 THEN 2 ELSE 0 END

IF @ErrCode = 0
begin
	IF @Para =1
	begin
		-- 등록된적 있는지 확인
		IF EXISTS (SELECT * FROM tbl_coupon_list WHERE seq = @EventSeq and Coupon_type = 1 and account_id = @UserID)
			SET @ErrCode = -1
	end
	ELSE IF @Para = 2
	begin
		-- 10랩달성시 status가 1인지 확인
		IF NOT EXISTS (SELECT * FROM tbl_coupon_list WHERE seq = @EventSeq and Coupon_type = 1 and account_id = @UserID and Status = 1)
			SET @ErrCode = -2
	end
	ELSE IF @Para = 3
	begin
		-- coupon_type = 1 로 등록 되어있어야 함
		IF NOT EXISTS (SELECT * FROM tbl_coupon_list WHERE seq = @EventSeq and Coupon_type = 1 and account_id = @UserID)
			SET @ErrCode = -3

		-- coupon_type = 2 가 등록되어있으면 않됨.
		IF @ErrCode = 0
		begin
			IF EXISTS (SELECT * FROM tbl_coupon_list WHERE seq = @EventSeq and Coupon_type = 2 and account_id = @UserID)
				SET @ErrCode = -4
		end
	end
	ELSE
	begin
		SET @ErrCode = -5
	end
end

if @ErrCode = 0
begin
	IF @Para IN (1,3)
	begin
		-- 쿠폰확인
		SELECT  top 1 @coupon_type = c.coupon_type, @coupon_str = c.coupon_str
			FROM tbl_coupon_master a
				INNER jOIN tbl_coupon_type b ON (a.seq=b.seq)
				INNER jOIN tbl_coupon_list c ON (b.seq=c.seq and b.coupon_type=c.coupon_type)
			WHERE 	a.seq = @EventSeq
					AND	b.coupon_type = CASE @Para WHEN 1 THEN 1 WHEN 3 THEN 2 END
					AND	a.reg_limit_dt > getdate()
					AND	c.reg_dt is null
			ORDER BY newid()
		IF @@ROWCOUNT <> 1
			SET @ErrCode = -6

		-- 쿠폰 지급하기
		IF @ErrCode = 0
		begin
			UPDATE tbl_coupon_list 
				SET	server_no = @server_no
					,account_id = @UserID
					,char_name = @CharName
					,status = CASE @Para WHEN 1 THEN 1 WHEN 3 THEN 2 END
					,reg_dt = getdate()
				WHERE	seq = @EventSeq
						AND	coupon_str = @coupon_str
						AND	coupon_type = @coupon_type
			IF @@ROWCOUNT <> 1 or @@ERROR <> 0
				SET @ErrCode = -7
		end
		ELSE
		begin
			SET @Result = -8
		end
	end
	ELSE IF @Para = 2
	begin
		UPDATE dbo.tbl_coupon_list
			SET status = 2
			WHERE seq = @EventSeq and Coupon_type = @coupon_type and account_id = @UserID and Status = 1
		IF @@ROWCOUNT <> 1 or @@ERROR <> 0
			SET @ErrCode = -9
	end
	ELSE
	begin
		SET @ErrCode = -10
	end
end

SET @Result = CASE @ErrCode WHEN 0 THEN @Para ELSE @ErrCode END

SELECT @Result
GO
/****** 개체:  StoredProcedure [dbo].[rasp_NHNEventAuction]    스크립트 날짜: 02/22/2010 15:17:48 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_NHNEventAuction
	작성자 		: 한동희
	작성일		: 2007.12.21 14:28
	최종수정자	: 한동희
	최종수정일 	: 2007.12.21 14:28
	설명 		: 옥션이벤트
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_NHNEventAuction]
	@UserID		varchar(20)
,	@ServerName	varchar(50)
,	@CharName	varchar(20)
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE
	@ErrCode		int
,	@Result			int
,	@server_no		tinyint
,	@seq			int
,	@coupon_type	tinyint
,	@coupon_str		varchar(30)

SET @ErrCode	= 0
SET @Result		= 0

-- @ServerName이 100,200,300.. 으로 입력되므로 뒤에 두자리를 자른다.
SET @server_no = CONVERT(tinyint, CONVERT(int, @ServerName) / 100)

-- 아이디당 한번만 지급되어야 한다.
IF @ErrCode = 0
begin
	IF EXISTS (SELECT * FROM tbl_coupon_list WHERE seq = 1 and account_id = @UserID)
		SET @ErrCode = -1
end

-- 옥션쿠폰하나가져오기
if @ErrCode = 0
begin
	SELECT  top 1 @seq = c.seq, @coupon_type = c.coupon_type, @coupon_str = c.coupon_str
		FROM tbl_coupon_master a
			INNER jOIN tbl_coupon_type b ON (a.seq=b.seq)
			INNER jOIN tbl_coupon_list c ON (b.seq=c.seq and b.coupon_type=c.coupon_type)
		WHERE 	a.seq = 1
				AND	b.coupon_type in (1,2,3,4,5,6) -- 1천원/3천원/5천원/50포인트/100포인트/500포인트 차례대로
				AND	a.reg_limit_dt > getdate()
				AND	c.reg_dt is null
		ORDER BY newid()
	IF @@ROWCOUNT <> 1
		SET @ErrCode = -2
end

-- 결과 처리
IF @ErrCode = 0
begin
	SET @Result = @coupon_type

	-- 옥션 쿠폰 지급하기
	UPDATE tbl_coupon_list 
		SET	server_no = @server_no
			,account_id = @UserID
			,char_name = @CharName
			,status = 10
			,reg_dt = getdate()
		WHERE	seq = 1
				AND	coupon_str = @coupon_str
				AND	coupon_type = @coupon_type
end
ELSE
begin
	SET @Result = 0
end

SELECT @Result
GO
/****** 개체:  StoredProcedure [dbo].[rasp_QuestStartCount]    스크립트 날짜: 02/22/2010 15:17:52 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_QuestStartCount
	작성자 		: 한동희
	작성일		: 2007.08.27 13:10
	최종수정자	: 한동희
	최종수정일 	: 2007.08.28 15:46
	설명 		: 퀘스트의 시작횟수를 카운트한다.
				@QuestType
					21 : QUEST_TYPE_HAPPYBEAN

				@QuestState
					0 : QUEST_HAPPYBEAN_STEP_NON 퀘스트취소
					10 : QUEST_HAPPYBEAN_STEP_START 퀘스트시작
					20 : QUEST_HAPPYBEAN_STEP_COMPLETE 퀘스트완료

				@Result 결과값
					0 = 퀘스트 불허. 1= 퀘스트 진행 허가. 2= 퀘스트 완료가 성공적으로 저장 되었음.
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_QuestStartCount]
	@UserID		varchar(20)
,	@ServerName	varchar(50)
,	@CharName	varchar(20)
,	@QuestType	int
,	@QuestState	int
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE
	@QUEST_TYPE_HAPPYBEAN	int
SET @QUEST_TYPE_HAPPYBEAN	= 21

DECLARE
	@QUEST_HAPPYBEAN_STEP_NON		int
,	@QUEST_HAPPYBEAN_STEP_START		int
,	@QUEST_HAPPYBEAN_STEP_COMPLETE	int
SET @QUEST_HAPPYBEAN_STEP_NON		= 0
SET @QUEST_HAPPYBEAN_STEP_START		= 10
SET @QUEST_HAPPYBEAN_STEP_COMPLETE	= 20

DECLARE
	@Result			int
,	@StartCount		int
,	@CompleteCount	int

SET @Result			= 0
SET @CompleteCount	= 0
SET @StartCount		= 0

-- 없으면 생성
IF NOT EXISTS ( SELECT * FROM [dbo].[tbl_QuestStartCount] WHERE [UserID] = @UserID)
begin
	INSERT [dbo].[tbl_QuestStartCount] ([UserID], [QuestType], [QuestStartCount]) VALUES (@UserID, @QuestType, 0)
end

-- 오늘의 완료횟수를 얻는다.
SET @CompleteCount = ISNULL( (SELECT COUNT(*) FROM [dbo].[tbl_hangame_Event_data] WHERE [EventID] = 2 and [UserID] = @UserID and [reg_date] >= CONVERT(varchar(10), GETDATE(), 120)), 0)
-- 시작횟수를 얻는다.
SET @StartCount = ISNULL( (SELECT [QuestStartCount] FROM [dbo].[tbl_QuestStartCount] WHERE [UserID] = @UserID and [QuestType] = @QuestType), 0)

BEGIN TRAN rasp_QuestStartCount

IF @QuestType = @QUEST_TYPE_HAPPYBEAN
begin
	IF @QuestState = @QUEST_HAPPYBEAN_STEP_NON
	begin
		UPDATE [dbo].[tbl_QuestStartCount] SET @StartCount = [QuestStartCount] = [QuestStartCount] - 1 WHERE [UserID] = @UserID and [QuestType] = @QuestType and [QuestStartCount] > 0
		IF @@ROWCOUNT <> 1
			SET @Result = -1
	end
	ELSE IF @QuestState = @QUEST_HAPPYBEAN_STEP_START
	begin
		IF @CompleteCount + @StartCount < 2
		begin
			UPDATE [dbo].[tbl_QuestStartCount] SET @StartCount = [QuestStartCount] = [QuestStartCount] + 1 WHERE [UserID] = @UserID and [QuestType] = @QuestType and [QuestStartCount] < 2
			IF @@ROWCOUNT = 1
				SET @Result = 1
			ELSE
				SET @Result = -2
		end
		ELSE
		begin
			SET @Result = -21
		end
	end
	ELSE IF @QuestState = @QUEST_HAPPYBEAN_STEP_COMPLETE
	begin
		IF @CompleteCount < 2
		begin
			UPDATE [dbo].[tbl_QuestStartCount] SET @StartCount = [QuestStartCount] = [QuestStartCount] - 1 WHERE [UserID] = @UserID and [QuestType] = @QuestType and [QuestStartCount] > 0
			IF @@ROWCOUNT <> 1
				SET @Result = -31

			INSERT [dbo].[tbl_hangame_event_data] ([reg_date], [EventID], [UserID], [ServerName], [CharName]) VALUES (GETDATE(), 2, @UserID, @ServerName, @CharName)
			IF @@ROWCOUNT <> 1
				SET @Result = -32

			IF @Result = 0
			begin
				UPDATE [dbo].[tbl_hangame_event_count] SET @CompleteCount = [Count] = [Count] + 1 WHERE [EventID] = 2 and [CountID] = 1
				IF @@ROWCOUNT = 1
					SET @Result = 2
				ELSE
					SET @Result = -33
			end
		end
		ELSE
		begin
			SET @Result = -33
		end
	end
	ELSE
	begin
		SET @Result = -99
	end
end
ELSE
begin
	SET @Result = -999
end

-- 성공인경우
IF @Result >= 0
begin
	COMMIT TRAN rasp_QuestStartCount
end
ELSE
begin
	ROLLBACK TRAN rasp_QuestStartCount
end

SELECT @Result, @QuestType, @StartCount, @CompleteCount
GO
/****** 개체:  StoredProcedure [dbo].[rasp_NHNEventWinter]    스크립트 날짜: 02/22/2010 15:17:50 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_NHNEventWinter
	작성자 		: 한동희
	작성일		: 2007.12.21 14:52
	최종수정자	: 한동희
	최종수정일 	: 2007.12.21 14:52
	설명 		: 슈퍼루키 광랩 이벤트
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_NHNEventWinter]
	@UserID		varchar(20)
,	@ServerName	varchar(50)
,	@CharName	varchar(20)
,	@Para		int
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

-- @ServerName이 100,200,300.. 으로 입력되므로 뒤에 두자리를 자른다.
SET @ServerName = CONVERT(varchar(20), CONVERT(int, @ServerName) / 100)

-- 계정당 퀘스트 종류별로 한번씩만 생성되어야 한다.
IF NOT EXISTS (SELECT * FROM dbo.tbl_hangame_event_data a JOIN dbo.tbl_hangame_event_data_status b ON a.reg_seq = b.reg_seq WHERE UserID = @UserID and b.StatusID = @Para)
begin
	INSERT [dbo].[tbl_hangame_event_data] ([EventID], [UserID], [ServerName], [CharName]) VALUES (1, @UserID, @ServerName, @CharName)
	INSERT [dbo].[tbl_hangame_event_data_status] ([reg_seq], [StatusID], [Status]) VALUES (@@IDENTITY, @Para, NULL)

	-- 등록카운트 업데이트
	UPDATE [dbo].[tbl_hangame_event_count] SET [Count] = [Count] + 1 WHERE [EventID] = 7 and [CountID] = @Para
	IF @@ROWCOUNT = 0
	begin
		INSERT [dbo].[tbl_hangame_event_count] ([EventID], [CountID], [Count], [Comment]) VALUES (7, @Para, 1, '슈퍼루키 광랩 이벤트')
	end

	-- 성공했을시 @Para값을 리턴.
	SELECT @Para
end
ELSE
begin
	SELECT 0
end
GO
/****** 개체:  StoredProcedure [dbo].[rasp_NHNEventGoPo]    스크립트 날짜: 02/22/2010 15:17:49 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_NHNEventGoPo
	작성자 		: 한동희
	작성일		: 2007.12.21 14:29
	최종수정자	: 한동희
	최종수정일 	: 2007.12.21 14:29
	설명 		: 고포 이벤트
					EventID=4, statusID=0 (statusID는0 : 미달성, 1: 달성, 2: 지급완료), status = P or G (P: 포커, G: 고스톱)
					게임서버에서 이벤트 유저가 레벨 달성시tbl_hangame_event_data_status.statusID=1 로 업데이트
					--StatusID = 1 : 포커
					--	Status = 0(미달성), 1(달성), 2(지급완료) 
					--StatusID = 2 : 고스톱
					--	Status = 0(미달성), 1(달성), 2(지급완료) 
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_NHNEventGoPo]
	@UserID		varchar(20)
,	@ServerName	varchar(50)
,	@CharName	varchar(20)
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

/*
DECLARE
	@reg_seq	int
,	@StatusID	int

SET @StatusID = NULL

-- 고스톱이나 포커이벤트 대상자로 등록되어있는지 확인한다.
SET @reg_seq = (SELECT reg_seq FROM dbo.tbl_hangame_event_data WHERE EventID = 4 and UserID = @UserID)
SET @StatusID = (SELECT StatusID FROM tbl_hangame_event_data_status WHERE reg_seq = @reg_seq and Status = 0)

IF @StatusID IS NULL
begin
	SELECT 0
	RETURN
end

-- 달성 상태로 변경한다.
UPDATE dbo.tbl_hangame_event_data_status SET Status = 1 WHERE reg_seq = @reg_seq and StatusID = @StatusID
UPDATE dbo.tbl_hangame_event_data set ServerName = @ServerName, CharName = @CharName WHERE reg_seq = @reg_seq

SELECT @StatusID
*/
DECLARE
	@reg_seq	int
,	@StatusType	int

SET @StatusType = 0

SET @reg_seq = (SELECT reg_seq FROM dbo.tbl_hangame_event_data WHERE EventID = 4 and UserID = @UserID)

-- 달성상태로 변경한다.
UPDATE dbo.tbl_hangame_event_data_status SET StatusID = 1, @StatusType = CASE Status WHEN 'P' THEN 1 WHEN 'G' THEN 2 ELSE 0 end WHERE reg_seq = @reg_seq and StatusID = 0
UPDATE dbo.tbl_hangame_event_data set ServerName = @ServerName, CharName = @CharName WHERE reg_seq = @reg_seq

SELECT @StatusType
GO
/****** 개체:  StoredProcedure [dbo].[rasp_NHNEventVip]    스크립트 날짜: 02/22/2010 15:17:50 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_NHNEventVip
	작성자 		: 한동희
	작성일		: 2007.12.21 14:34
	최종수정자	: 한동희
	최종수정일 	: 2007.12.21 14:34
	설명 		: VIP이벤트
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_NHNEventVip]
	@EventID	int
,	@UserID		varchar(20)
,	@ServerName	varchar(50)
,	@CharName	varchar(20)
,	@Para		int
,	@MaxCount	int = 0
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

-- @ServerName이 100,200,300.. 으로 입력되므로 뒤에 두자리를 자른다.
SET @ServerName = CONVERT(varchar(20), CONVERT(int, @ServerName) / 100)

-- 최대 등록가능 수량을 제한한다.
IF @MaxCount > 0
begin
	IF @MaxCount <= (SELECT [Count] FROM [dbo].[tbl_hangame_event_count] WHERE [EventID] = @EventID and [CountID] = 1)
	begin
		SELECT 0
		RETURN
	end
end

IF @Para = 1
begin
	-- 한번만 생성되어야 한다.
	IF NOT EXISTS (SELECT * FROM [dbo].[tbl_hangame_event_data] WHERE [EventID] = @EventID and [UserID] = @UserID)
	begin
		-- 등록
		INSERT [dbo].[tbl_hangame_event_data] ([EventID], [UserID], [ServerName], [CharName]) VALUES (@EventID, @UserID, @ServerName, @CharName)
		INSERT [dbo].[tbl_hangame_event_data_status] ([reg_seq], [StatusID], [Status]) VALUES (@@IDENTITY, 1, 0)

		-- 등록카운트 업데이트
		UPDATE [dbo].[tbl_hangame_event_count] SET [Count] = [Count] + 1 WHERE [EventID] = @EventID and [CountID] = 1
		IF @@ROWCOUNT = 0
		begin
			INSERT [dbo].[tbl_hangame_event_count] ([EventID], [CountID], [Count], [Comment]) VALUES (@EventID, 1, 1, 'VIP이벤트 대상 등록')
		end
	end

	SELECT 0
end
ELSE IF @Para = 2
begin
	-- 이미 등록되어있는 캐릭터만 해당됨
	UPDATE b SET b.Status = 1 FROM [dbo].[tbl_hangame_event_data] a JOIN [dbo].[tbl_hangame_event_data_status] b ON a.reg_seq = b.reg_seq WHERE a.[UserID] = @UserID and a.[ServerName] = @Servername and a.[CharName] = @CharName and b.StatusID = 1 and b.Status = 0
	IF @@ROWCOUNT = 1 and @@ERROR = 0
		SELECT 1
	ELSE
		SELECT 0
end
GO
/****** 개체:  StoredProcedure [dbo].[rasp_NHNEventPica]    스크립트 날짜: 02/22/2010 15:17:49 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_NHNEventPica
	작성자 		: 한동희
	작성일		: 2007.12.21 14:27
	최종수정자	: 한동희
	최종수정일 	: 2007.12.21 14:27
	설명 		: PC방이벤트
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_NHNEventPica]
	@UserID		varchar(20)
,	@ServerName	varchar(50)
,	@CharName	varchar(20)
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

-- @ServerName이 100,200,300.. 으로 입력되므로 뒤에 두자리를 자른다.
SET @ServerName = CONVERT(varchar(20), CONVERT(int, @ServerName) / 100)

-- 최대 등록가능 수량을 제한한다.
IF 10000 <= (SELECT [Count] FROM [dbo].[tbl_hangame_event_count] WHERE [EventID] = 1 and [CountID] = 1)
begin
	SELECT 0
	RETURN
end

-- 한번만 생성되어야 한다.
IF NOT EXISTS (SELECT * FROM [dbo].[tbl_hangame_event_data] WHERE [UserID] = @UserID)
begin
	-- 등록
	INSERT [dbo].[tbl_hangame_event_data] ([EventID], [UserID], [ServerName], [CharName]) VALUES (1, @UserID, @ServerName, @CharName)
	INSERT [dbo].[tbl_hangame_event_data_status] ([reg_seq], [StatusID], [Status]) VALUES (@@IDENTITY, 0, NULL)

	-- 등록카운트 업데이트
	UPDATE [dbo].[tbl_hangame_event_count] SET [Count] = [Count] + 1 WHERE [EventID] = 1 and [CountID] = 1
	IF @@ROWCOUNT = 0
	begin
		INSERT [dbo].[tbl_hangame_event_count] ([EventID], [CountID], [Count], [Comment]) VALUES (1, 1, 1, '피카이벤트 대상 등록')
	end

	SELECT 1
end
ELSE
begin
	SELECT 0
end
GO
/****** 개체:  StoredProcedure [dbo].[rasp_NormalEvent]    스크립트 날짜: 02/22/2010 15:17:51 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_NormalEvent
	작성자 		: 한동희
	작성일		: 2007.09.17 17:23
	최종수정자	: 한동희
	최종수정일 	: 2007.09.17 17:23
	설명 		: 일반적인 이벤트 처리용 (계정당 한번만 입력되는 이벤트용)
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_NormalEvent]
	@EventID		int
,	@UserID			varchar(20)
,	@ServerName		varchar(50)
,	@CharName		varchar(20)
,	@MaxCount		int
,	@CountComment	varchar(500)
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

-- @ServerName이 100,200,300.. 으로 입력되므로 뒤에 두자리를 자른다.
SET @ServerName = CONVERT(varchar(20), CONVERT(int, @ServerName) / 100)

-- 최대 등록가능 수량으로 제한한다. (0이면 무제한)
IF @MaxCount > 0
begin
	IF @MaxCount <= (SELECT [Count] FROM [dbo].[tbl_hangame_event_count] WHERE [EventID] = @EventID and [CountID] = 1)
	begin
		SELECT 0
		RETURN
	end
end

-- 한번만 생성되어야 한다.
IF NOT EXISTS (SELECT * FROM [dbo].[tbl_hangame_event_data] WHERE [UserID] = @UserID)
begin
	-- 등록
	INSERT [dbo].[tbl_hangame_event_data] ([EventID], [UserID], [ServerName], [CharName]) VALUES (@EventID, @UserID, @ServerName, @CharName)
	INSERT [dbo].[tbl_hangame_event_data_status] ([reg_seq], [StatusID], [Status]) VALUES (@@IDENTITY, 0, NULL)

	-- 등록카운트 업데이트
	UPDATE [dbo].[tbl_hangame_event_count] SET [Count] = [Count] + 1 WHERE [EventID] = @EventID and [CountID] = 1
	IF @@ROWCOUNT = 0
	begin
		INSERT [dbo].[tbl_hangame_event_count] ([EventID], [CountID], [Count], [Comment]) VALUES (@EventID, 1, 1, @CountComment)
	end

	SELECT 1
end
ELSE
begin
	SELECT 0
end
GO
/****** 개체:  StoredProcedure [dbo].[rasp_Update_PersonName]    스크립트 날짜: 02/22/2010 15:17:53 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rasp_Update_PersonName
	작성자 		: 한동희
	작성일		: 2007.09.11 01:31
	최종수정자	: 한동희
	최종수정일 	: 2007.10.19 15:27
	설명 		: 이벤트
=============================================================================*/
CREATE PROCEDURE [dbo].[rasp_Update_PersonName]
	@ServerName	sysname
,	@PersonID	int
,	@PersonName	varchar(20)
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE
	@TableName		sysname
,	@ProcedureName	sysname
,	@UpdateQuery	nvarchar(4000)

SET @TableName = 'tbl_PersonName_' + @Servername
SET @ProcedureName = 'rasp_Update_PersonName_' + @ServerName

IF @PersonName IS NULL
	SET @PersonName = ''

-- PersonName 참조테이블을 생성한다.
IF NOT EXISTS (SELECT * FROM SYSOBJECTS WHERE NAME = @TableName)
begin
	EXEC dbo.rasp_MakePersonNameTable @TableName
end

-- PersonName 참조프로시져를 생성한다.
IF NOT EXISTS (SELECT * FROM SYSOBJECTS WHERE NAME = @ProcedureName)
begin
	EXEC dbo.rasp_MakePersonNameProcedure @ProcedureName, @TableName
end

SET @UpdateQuery = N'EXEC dbo.' + @ProcedureName + N' @PersonID, @PersonName'
EXEC sp_executesql @UpdateQuery, N'@PersonID int, @PersonName varchar(20)', @PersonID, @PersonName
GO
/****** 개체:  StoredProcedure [dbo].[rasp_Update_PersonName_GoonzuSpecial01]    스크립트 날짜: 02/22/2010 15:17:53 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
CREATE PROCEDURE [dbo].[rasp_Update_PersonName_GoonzuSpecial01]
			@PersonID	int
		,	@PersonName	varchar(20)
		AS
		SET NOCOUNT ON
		SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED
		DECLARE @Name varchar(20)
		SELECT @Name = [PersonName] FROM dbo.tbl_PersonName_GoonzuSpecial01 WHERE [PersonID] = @PersonID
		IF @Name = @PersonName
		begin
			RETURN
		end
		IF @Name IS NULL
		begin
		INSERT dbo.tbl_PersonName_GoonzuSpecial01 values (@PersonID, @PersonName)
		end
		ELSE
		begin
			UPDATE dbo.tbl_PersonName_GoonzuSpecial01 set PersonName = @PersonName WHERE [PersonID] = @PersonID
		end
GO
/****** 개체:  StoredProcedure [dbo].[rsp_Log4]    스크립트 날짜: 02/22/2010 15:18:01 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rsp_Log4
	작성자 		: 한동희
	작성일		: 2009.01.22 04:31
	설명 		: 로그 저장
	수정		:
		2009-02-22 00:36 / 한동희 / PersonName을 로그인시에만 업데이트
=============================================================================*/
CREATE PROCEDURE [dbo].[rsp_Log4]
	@UseLog					int
,	@ServerName				varchar(50)
,	@Time					datetime
,	@IP						varchar(15) = NULL
,	@CommandType			smallint = NULL
,	@CommandIndex			smallint = NULL
,	@Reason					tinyint = NULL
,	@IDNum					int = NULL
,	@PersonName				varchar(20) = NULL
,	@PersonID				int = NULL
,	@Level					int = NULL
,	@Exp					bigint = NULL
,	@Money					bigint = NULL
,	@MoneySum				bigint = NULL
,	@ItemUnique				smallint = NULL
,	@ItemNum				smallint = NULL
,	@ItemData				binary(16) = NULL
,	@DateYear				tinyint = NULL
,	@DateMonth				tinyint = NULL
,	@DateDay				tinyint = NULL
,	@DateUseDay				smallint = NULL
,	@MakerPersonID			int = NULL
,	@ElementType			tinyint = NULL
,	@ElementPower			smallint = NULL
,	@SID					int = NULL
,	@Palette				smallint = NULL
,	@UseCrystalNum			tinyint = NULL
,	@Crystal1_Type			smallint = NULL
,	@Crystal1_Dur			smallint = NULL
,	@Crystal1_MaxDur		smallint = NULL
,	@Crystal1_Ability		tinyint = NULL
,	@Crystal1_AbilityNum	tinyint = NULL
,	@Crystal2_Type			smallint = NULL
,	@Crystal2_Dur			smallint = NULL
,	@Crystal2_MaxDur		smallint = NULL
,	@Crystal2_Ability		tinyint = NULL
,	@Crystal2_AbilityNum	tinyint = NULL
,	@Crystal3_Type			smallint = NULL
,	@Crystal3_Dur			smallint = NULL
,	@Crystal3_MaxDur		smallint = NULL
,	@Crystal3_Ability		tinyint = NULL
,	@Crystal3_AbilityNum	tinyint = NULL
,	@Crystal4_Type			smallint = NULL
,	@Crystal4_Dur			smallint = NULL
,	@Crystal4_MaxDur		smallint = NULL
,	@Crystal4_Ability		tinyint = NULL
,	@Crystal4_AbilityNum	tinyint = NULL
,	@Crystal5_Type			smallint = NULL
,	@Crystal5_Dur			smallint = NULL
,	@Crystal5_MaxDur		smallint = NULL
,	@Crystal5_Ability		tinyint = NULL
,	@Crystal5_AbilityNum	tinyint = NULL
,	@ItemSum				int = NULL
,	@SummonIndex			int = NULL
,	@SummonKind				smallint = NULL
,	@SummonName				varchar(12) = NULL
,	@SummonStatus			tinyint = NULL
,	@SummonAttackType		tinyint = NULL
,	@SummonIdentity			tinyint = NULL
,	@SummonStr				int = NULL
,	@SummonDex				int = NULL
,	@SummonVit				int = NULL
,	@SummonMag				int = NULL
,	@SummonLuk				int = NULL
,	@SummonExp				bigint = NULL
,	@SummonLevel			smallint = NULL
,	@SummonBonus			smallint = NULL
,	@SummonLife				int = NULL
,	@SummonMana				int = NULL
,	@Scroll1Unique			smallint = NULL
,	@Scroll1Percent			smallint = NULL
,	@Scroll2Unique			smallint = NULL
,	@Scroll2Percent			smallint = NULL
,	@TakeInMinute			int = NULL
,	@MonKind				int = NULL
,	@TargetPersonID			int = NULL
,	@VillageUnique			int = NULL
,	@NpcKind				smallint = NULL
,	@Hungry					smallint = NULL
,	@InnerOrg1				tinyint = NULL
,	@InnerOrg2				tinyint = NULL
,	@InnerOrg3				tinyint = NULL
,	@InnerOrg4				tinyint = NULL
,	@Org1Disease			tinyint = NULL
,	@Org2Disease			tinyint = NULL
,	@Org3Disease			tinyint = NULL
,	@Org4Disease			int = NULL
,	@HealthPoint			tinyint = NULL
,	@RPPoint				int = NULL
,	@FameExp				int = NULL
,	@Param1					bigint = NULL
,	@Param2					bigint = NULL
,	@Param3					bigint = NULL
,	@Param4					bigint = NULL
,	@Param5					bigint = NULL
,	@CharParam1				varchar(50) = NULL
,	@CharParam2				varchar(50) = NULL
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE
	@TableName		sysname
,	@DateName		sysname
,	@Query			nvarchar(4000)
,	@IdenNum		int


IF @ItemUnique IS NULL
	SET @ItemData = NULL

SET @TableName = N'goonzu_log4_' + CONVERT(sysname, @ServerName)
SET @DateName = N'_' + CONVERT(nvarchar(20), @Time, 112)

-- 로그테이블이 없으면 새로 만든다.
EXEC dbo.rasp_MakeLogTable4 @TableName, @DateName

-- 로그인인 경우 PersonID - PersonName 참조 테이블을 업데이트한다.
IF (@CommandType = 1 and @CommandIndex = 1) and @PersonID <> 0 and @PersonName IS NOT NULL
begin
	EXEC dbo.rasp_Update_PersonName @Servername, @PersonID, @PersonName
end

---------------------------------------------------------------------
-- Main 로그
---------------------------------------------------------------------
SET @Query = N'INSERT dbo.' + @TableName + '_Main' + @DateName + N' ([cdate],[IP],[CommandType],[CommandIndex],[Reason],[IDNum],[PersonID],[Level],[Exp],[Money],[MoneySum],[ItemSum],[MonKind],[TargetPersonID],[VillageUnique],[NpcKind],[RPPoint],[FameExp])
	VALUES (@Time,@IP,@CommandType,@CommandIndex,@Reason,@IDNum,@PersonID,@Level,@Exp,@Money,@MoneySum,@ItemSum,@MonKind,@TargetPersonID,@VillageUnique,@NpcKind,@RPPoint,@FameExp)'
EXEC sp_executesql
				@Query,
				N'	@Time				datetime
				,	@IP					varchar(15)
				,	@CommandType		smallint
				,	@CommandIndex		smallint
				,	@Reason				tinyint
				,	@IDNum				int
				,	@PersonID			int
				,	@Level				int
				,	@Exp				bigint
				,	@Money				bigint
				,	@MoneySum			bigint
				,	@ItemSum			int
				,	@MonKind			int
				,	@TargetPersonID		int
				,	@VillageUnique		int
				,	@NpcKind			smallint
				,	@RPPoint			int
				,	@FameExp			int',
				@Time,@IP,@CommandType,@CommandIndex,@Reason,@IDNum,@PersonID,@Level,@Exp,@Money,@MoneySum,@ItemSum,@MonKind,@TargetPersonID,@VillageUnique,@NpcKind,@RPPoint,@FameExp

---------------------------------------------------------------------
-- @IdenNum 얻기
---------------------------------------------------------------------
SET @IdenNum = IDENT_CURRENT( @TableName + '_Main' + @DateName )

---------------------------------------------------------------------
-- Item 로그
---------------------------------------------------------------------
IF @ItemUnique IS NOT NULL
begin
	SET @Query = N'INSERT dbo.' + @TableName + '_Item' + @DateName  + N' ([reg_seq], [ItemUnique],[ItemNum],[ItemData],[DateYear],[DateMonth],[DateDay],[DateUseDay],[MakerPersonID],[ElementType],[ElementPower],[SID],[Palette],[UseCrystalNum],[Crystal1_Type],[Crystal1_Dur],[Crystal1_MaxDur],[Crystal1_Ability],[Crystal1_AbilityNum],[Crystal2_Type],[Crystal2_Dur],[Crystal2_MaxDur],[Crystal2_Ability],[Crystal2_AbilityNum],[Crystal3_Type],[Crystal3_Dur],[Crystal3_MaxDur],[Crystal3_Ability],[Crystal3_AbilityNum],[Crystal4_Type],[Crystal4_Dur],[Crystal4_MaxDur],[Crystal4_Ability],[Crystal4_AbilityNum],[Crystal5_Type],[Crystal5_Dur],[Crystal5_MaxDur],[Crystal5_Ability],[Crystal5_AbilityNum])
		VALUES (@IdenNum, @ItemUnique,@ItemNum,@ItemData,@DateYear,@DateMonth,@DateDay,@DateUseDay,@MakerPersonID,@ElementType,@ElementPower,@SID,@Palette,@UseCrystalNum,@Crystal1_Type,@Crystal1_Dur,@Crystal1_MaxDur,@Crystal1_Ability,@Crystal1_AbilityNum,@Crystal2_Type,@Crystal2_Dur,@Crystal2_MaxDur,@Crystal2_Ability,@Crystal2_AbilityNum,@Crystal3_Type,@Crystal3_Dur,@Crystal3_MaxDur,@Crystal3_Ability,@Crystal3_AbilityNum,@Crystal4_Type,@Crystal4_Dur,@Crystal4_MaxDur,@Crystal4_Ability,@Crystal4_AbilityNum,@Crystal5_Type,@Crystal5_Dur,@Crystal5_MaxDur,@Crystal5_Ability,@Crystal5_AbilityNum)'
	EXEC sp_executesql
					@Query,
					N'	@IDenNum				int
					,	@ItemUnique				smallint
					,	@ItemNum				smallint
					,	@ItemData				binary(16)
					,	@DateYear				tinyint
					,	@DateMonth				tinyint
					,	@DateDay				tinyint
					,	@DateUseDay				smallint
					,	@MakerPersonID			int
					,	@ElementType			tinyint
					,	@ElementPower			smallint
					,	@SID					int
					,	@Palette				smallint
					,	@UseCrystalNum			tinyint
					,	@Crystal1_Type			smallint
					,	@Crystal1_Dur			smallint
					,	@Crystal1_MaxDur		smallint
					,	@Crystal1_Ability		tinyint
					,	@Crystal1_AbilityNum	tinyint
					,	@Crystal2_Type			smallint
					,	@Crystal2_Dur			smallint
					,	@Crystal2_MaxDur		smallint
					,	@Crystal2_Ability		tinyint
					,	@Crystal2_AbilityNum	tinyint
					,	@Crystal3_Type			smallint
					,	@Crystal3_Dur			smallint
					,	@Crystal3_MaxDur		smallint
					,	@Crystal3_Ability		tinyint
					,	@Crystal3_AbilityNum	tinyint
					,	@Crystal4_Type			smallint
					,	@Crystal4_Dur			smallint
					,	@Crystal4_MaxDur		smallint
					,	@Crystal4_Ability		tinyint
					,	@Crystal4_AbilityNum	tinyint
					,	@Crystal5_Type			smallint
					,	@Crystal5_Dur			smallint
					,	@Crystal5_MaxDur		smallint
					,	@Crystal5_Ability		tinyint
					,	@Crystal5_AbilityNum	tinyint',
					@IdenNum, @ItemUnique,@ItemNum,@ItemData,@DateYear,@DateMonth,@DateDay,@DateUseDay,@MakerPersonID,@ElementType,@ElementPower,@SID,@Palette,@UseCrystalNum,@Crystal1_Type,@Crystal1_Dur,@Crystal1_MaxDur,@Crystal1_Ability,@Crystal1_AbilityNum,@Crystal2_Type,@Crystal2_Dur,@Crystal2_MaxDur,@Crystal2_Ability,@Crystal2_AbilityNum,@Crystal3_Type,@Crystal3_Dur,@Crystal3_MaxDur,@Crystal3_Ability,@Crystal3_AbilityNum,@Crystal4_Type,@Crystal4_Dur,@Crystal4_MaxDur,@Crystal4_Ability,@Crystal4_AbilityNum,@Crystal5_Type,@Crystal5_Dur,@Crystal5_MaxDur,@Crystal5_Ability,@Crystal5_AbilityNum
end

---------------------------------------------------------------------
-- Summon 로그
---------------------------------------------------------------------
IF @SummonIndex IS NOT NULL
begin
	SET @Query = N'INSERT dbo.' + @TableName + '_Summon' + @DateName + N' ([reg_seq], [SummonIndex],[SummonKind],[SummonName],[SummonStatus],[SummonAttackType],[SummonIdentity],[SummonStr],[SummonDex],[SummonVit],[SummonMag],[SummonLuk],[SummonExp],[SummonLevel],[SummonBonus],[SummonLife],[SummonMana],[Scroll1Unique],[Scroll1Percent],[Scroll2Unique],[Scroll2Percent],[TakeInMinute])
		VALUES (@IdenNum, @SummonIndex,@SummonKind,@SummonName,@SummonStatus,@SummonAttackType,@SummonIdentity,@SummonStr,@SummonDex,@SummonVit,@SummonMag,@SummonLuk,@SummonExp,@SummonLevel,@SummonBonus,@SummonLife,@SummonMana,@Scroll1Unique,@Scroll1Percent,@Scroll2Unique,@Scroll2Percent,@TakeInMinute)'
	EXEC sp_executesql
					@Query,
					N'	@IDenNum			int
					,	@SummonIndex		int
					,	@SummonKind			smallint
					,	@SummonName			varchar(12)
					,	@SummonStatus		tinyint
					,	@SummonAttackType	tinyint
					,	@SummonIdentity		tinyint
					,	@SummonStr			int
					,	@SummonDex			int
					,	@SummonVit			int
					,	@SummonMag			int
					,	@SummonLuk			int
					,	@SummonExp			bigint
					,	@SummonLevel		smallint
					,	@SummonBonus		smallint
					,	@SummonLife			int
					,	@SummonMana			int
					,	@Scroll1Unique		smallint
					,	@Scroll1Percent		smallint
					,	@Scroll2Unique		smallint
					,	@Scroll2Percent		smallint
					,	@TakeInMinute		int',
					@IdenNum, @SummonIndex,@SummonKind,@SummonName,@SummonStatus,@SummonAttackType,@SummonIdentity,@SummonStr,@SummonDex,@SummonVit,@SummonMag,@SummonLuk,@SummonExp,@SummonLevel,@SummonBonus,@SummonLife,@SummonMana,@Scroll1Unique,@Scroll1Percent,@Scroll2Unique,@Scroll2Percent,@TakeInMinute
end

---------------------------------------------------------------------
-- Health 로그
---------------------------------------------------------------------
IF @Hungry IS NOT NULL
begin
	SET @Query = N'INSERT dbo.' + @TableName + '_Health' + @DateName + N' ([reg_seq], [Hungry],[InnerOrg1],[InnerOrg2],[InnerOrg3],[InnerOrg4],[Org1Disease],[Org2Disease],[Org3Disease],[Org4Disease],[HealthPoint])
		VALUES (@IdenNum, @Hungry,@InnerOrg1,@InnerOrg2,@InnerOrg3,@InnerOrg4,@Org1Disease,@Org2Disease,@Org3Disease,@Org4Disease,@HealthPoint)'
	EXEC sp_executesql
					@Query,
					N'	@IDenNum			int
					,	@Hungry				smallint
					,	@InnerOrg1			tinyint
					,	@InnerOrg2			tinyint
					,	@InnerOrg3			tinyint
					,	@InnerOrg4			tinyint
					,	@Org1Disease		tinyint
					,	@Org2Disease		tinyint
					,	@Org3Disease		tinyint
					,	@Org4Disease		tinyint
					,	@HealthPoint		tinyint',
					@IdenNum, @Hungry,@InnerOrg1,@InnerOrg2,@InnerOrg3,@InnerOrg4,@Org1Disease,@Org2Disease,@Org3Disease,@Org4Disease,@HealthPoint
end

---------------------------------------------------------------------
-- Param 로그
---------------------------------------------------------------------
IF @Param1 IS NOT NULL or @Param2 IS NOT NULL or @Param3 IS NOT NULL or @Param4 IS NOT NULL or @Param5 IS NOT NULL or @CharParam1 is NOT NULL or @CharParam2 is NOT NULL
begin
	SET @Query = N'INSERT dbo.' + @TableName + '_Param' + @DateName + N' ([reg_seq], [Param1],[Param2],[Param3],[Param4],[Param5],[CharParam1],[CharParam2])
		VALUES (@IdenNum, @Param1,@Param2,@Param3,@Param4,@Param5,@CharParam1,@CharParam2)'
	EXEC sp_executesql
					@Query,
					N'	@IDenNum			int
					,	@Param1				bigint
					,	@Param2				bigint
					,	@Param3				bigint
					,	@Param4				bigint
					,	@Param5				bigint
					,	@CharParam1			varchar(50)
					,	@CharParam2			varchar(50)',
					@IdenNum, @Param1,@Param2,@Param3,@Param4,@Param5,@CharParam1,@CharParam2
end
GO
/****** 개체:  StoredProcedure [dbo].[rsp_CouponEventSet]    스크립트 날짜: 02/22/2010 15:17:54 ******/
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO
/*=============================================================================
	프로시저명	: rsp_CouponEventSet
	작성자 		: 한동희
	작성일		: 2007.09.11 01:31
	최종수정자	: 한동희
	최종수정일 	: 2007.12.21 14:53
	설명 		: NHN 이벤트
=============================================================================*/
CREATE PROCEDURE [dbo].[rsp_CouponEventSet]
	@EventType	int
,	@UserID		varchar(20)
,	@ServerName	varchar(50)
,	@CharName	varchar(20)
,	@Para		int
AS
SET NOCOUNT ON
SET XACT_ABORT ON
SET TRANSACTION ISOLATION LEVEL READ UNCOMMITTED

DECLARE
	@GAMEROOM_COUPON_EVENT	int
,	@AUCTION_COUPON_EVENT	int
,	@GOSTOP_POKER_EVENT		int
,	@HAN_GAME_VIP_EVENT		int
,	@NOW_COM_EVENT			int
,	@WINTER_EVENT			int

SELECT
	@GAMEROOM_COUPON_EVENT	= 1
,	@AUCTION_COUPON_EVENT	= 2
,	@GOSTOP_POKER_EVENT		= 4
,	@HAN_GAME_VIP_EVENT		= 5
,	@NOW_COM_EVENT			= 6
,	@WINTER_EVENT			= 7

IF @EventType = @WINTER_EVENT
begin
	EXEC [dbo].[rasp_NHNEventWinter] @UserID, @ServerName, @CharName, @Para
end
ELSE IF @EventType = @NOW_COM_EVENT
begin
	EXEC [dbo].[rasp_NHNEventNowCom] @UserID, @ServerName, @CharName, @Para
end
ELSE IF @EventType = @HAN_GAME_VIP_EVENT
begin
	EXEC [dbo].[rasp_NHNEventVip] @EventType, @UserID, @ServerName, @CharName, @Para
end
ELSE IF @EventType = @GOSTOP_POKER_EVENT
begin
	EXEC [dbo].[rasp_NHNEventGoPo] @UserID, @ServerName, @CharName
end
ELSE IF @EventType = @AUCTION_COUPON_EVENT
begin
	EXEC [dbo].[rasp_NHNEventAuction] @UserID, @ServerName, @CharName
end
ELSE IF @EventType = @GAMEROOM_COUPON_EVENT
begin
	EXEC [dbo].[rasp_NHNEventPica] @UserID, @ServerName, @CharName
end
GO
/****** 개체:  ForeignKey [FK_tbl_hangame_event_data_status_tbl_hangame_event_data]    스크립트 날짜: 02/22/2010 15:18:54 ******/
ALTER TABLE [dbo].[tbl_hangame_event_data_status]  WITH CHECK ADD  CONSTRAINT [FK_tbl_hangame_event_data_status_tbl_hangame_event_data] FOREIGN KEY([reg_seq])
REFERENCES [dbo].[tbl_hangame_event_data] ([reg_seq])
GO
ALTER TABLE [dbo].[tbl_hangame_event_data_status] CHECK CONSTRAINT [FK_tbl_hangame_event_data_status_tbl_hangame_event_data]
GO
/****** 개체:  ForeignKey [FK_tbl_hangame_event_data_tbl_hangame_event]    스크립트 날짜: 02/22/2010 15:18:57 ******/
ALTER TABLE [dbo].[tbl_hangame_event_data]  WITH NOCHECK ADD  CONSTRAINT [FK_tbl_hangame_event_data_tbl_hangame_event] FOREIGN KEY([EventID])
REFERENCES [dbo].[tbl_hangame_event] ([EventID])
GO
ALTER TABLE [dbo].[tbl_hangame_event_data] CHECK CONSTRAINT [FK_tbl_hangame_event_data_tbl_hangame_event]
GO
/****** 개체:  ForeignKey [FK_tbl_hangame_event_count_tbl_hangame_event]    스크립트 날짜: 02/22/2010 15:18:59 ******/
ALTER TABLE [dbo].[tbl_hangame_event_count]  WITH CHECK ADD  CONSTRAINT [FK_tbl_hangame_event_count_tbl_hangame_event] FOREIGN KEY([EventID])
REFERENCES [dbo].[tbl_hangame_event] ([EventID])
GO
ALTER TABLE [dbo].[tbl_hangame_event_count] CHECK CONSTRAINT [FK_tbl_hangame_event_count_tbl_hangame_event]
GO
/****** 개체:  ForeignKey [FK__tbl_coupon___seq__24927208]    스크립트 날짜: 02/22/2010 15:19:03 ******/
ALTER TABLE [dbo].[tbl_coupon_type]  WITH CHECK ADD FOREIGN KEY([seq])
REFERENCES [dbo].[tbl_coupon_master] ([seq])
GO
/****** 개체:  ForeignKey [FK__tbl_coupon_list__239E4DCF]    스크립트 날짜: 02/22/2010 15:19:11 ******/
ALTER TABLE [dbo].[tbl_coupon_list]  WITH CHECK ADD FOREIGN KEY([seq], [coupon_type])
REFERENCES [dbo].[tbl_coupon_type] ([seq], [coupon_type])
GO
/****** 개체:  ForeignKey [FK__tbl_coupon_item___22AA2996]    스크립트 날짜: 02/22/2010 15:19:13 ******/
ALTER TABLE [dbo].[tbl_coupon_item_list]  WITH CHECK ADD FOREIGN KEY([seq], [coupon_type])
REFERENCES [dbo].[tbl_coupon_type] ([seq], [coupon_type])
GO
IF OBJECT_ID(N'dbo.tbl_QueryLog', N'U') IS NULL
BEGIN
    CREATE TABLE [dbo].[tbl_QueryLog](
        [LogID]        [bigint] IDENTITY(1,1) NOT NULL PRIMARY KEY,
        [Reg_Date]     [datetime] NOT NULL CONSTRAINT [DF_tbl_QueryLog_RegDate] DEFAULT (GETDATE()),
        [LogTime]      [varchar](30) NULL,
        [Command]      [varchar](50) NULL,
        [PersonID]     [int] NULL,
        [DstPersonID]  [int] NULL,
        [ItemUnique]   [int] NULL,
        [QueryText]    [varchar](1024) NULL
    );
END
GO

IF OBJECT_ID(N'dbo.tbl_ToolsLog', N'U') IS NULL
BEGIN
    CREATE TABLE [dbo].[tbl_ToolsLog](
        [LogID]        [bigint] IDENTITY(1,1) NOT NULL PRIMARY KEY,
        [Reg_Date]     [datetime] NOT NULL CONSTRAINT [DF_tbl_ToolsLog_RegDate] DEFAULT (GETDATE()),
        [ServerName]   [varchar](50) NULL,
        [Command]      [varchar](50) NULL,
        [AccountID]    [varchar](40) NULL,
        [CharName]     [varchar](40) NULL,
        [LogText]      [varchar](1024) NULL
    );
END
GO

IF OBJECT_ID(N'dbo.rsp_LogInsert', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_LogInsert];
GO
CREATE PROCEDURE [dbo].[rsp_LogInsert]
    @szTime        varchar(30) = NULL,
    @szCommand     varchar(50) = NULL,
    @siPersonID    int = 0,
    @siDstPersonID int = 0,
    @siItemUnique  int = 0,
    @szQuery       varchar(1024) = NULL
AS
BEGIN
    SET NOCOUNT ON;
    INSERT INTO dbo.tbl_QueryLog (LogTime, Command, PersonID, DstPersonID, ItemUnique, QueryText)
    VALUES (@szTime, @szCommand, @siPersonID, @siDstPersonID, @siItemUnique, @szQuery);
END
GO

IF OBJECT_ID(N'dbo.rsp_New_Log', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_New_Log];
GO
CREATE PROCEDURE [dbo].[rsp_New_Log]
    @szTime        varchar(30) = NULL,
    @szCommand     varchar(50) = NULL,
    @siPersonID    int = 0,
    @siDstPersonID int = 0,
    @siItemUnique  int = 0,
    @szQuery       varchar(1024) = NULL
AS
BEGIN
    SET NOCOUNT ON;
    EXEC dbo.rsp_LogInsert @szTime, @szCommand, @siPersonID, @siDstPersonID, @siItemUnique, @szQuery;
END
GO

IF OBJECT_ID(N'dbo.rsp_ToolsLogSet', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_ToolsLogSet];
GO
CREATE PROCEDURE [dbo].[rsp_ToolsLogSet]
    @szServerName varchar(50) = NULL,
    @szCommand    varchar(50) = NULL,
    @szAccountID  varchar(40) = NULL,
    @szCharName   varchar(40) = NULL,
    @szLog        varchar(1024) = NULL
AS
BEGIN
    SET NOCOUNT ON;
    INSERT INTO dbo.tbl_ToolsLog (ServerName, Command, AccountID, CharName, LogText)
    VALUES (@szServerName, @szCommand, @szAccountID, @szCharName, @szLog);
END
GO

IF OBJECT_ID(N'dbo.rsp_PersonalLog3', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_PersonalLog3];
GO
CREATE PROCEDURE [dbo].[rsp_PersonalLog3]
    @szLoginID     varchar(40) = '',
    @szLoginPW     varchar(40) = '',
    @szServerName  varchar(50) = '',
    @szPersonName  varchar(20) = '',
    @szDstName     varchar(20) = '',
    @szItemUnique  varchar(20) = '',
    @szStartDate   varchar(30) = '',
    @szEndDate     varchar(30) = '',
    @szLogTxt      varchar(256) = ''
AS
BEGIN
    SET NOCOUNT ON;
    SELECT 1 WHERE 1 = 0;
END
GO

IF OBJECT_ID(N'dbo.rsp_PersonalNewLog', N'P') IS NOT NULL DROP PROCEDURE [dbo].[rsp_PersonalNewLog];
GO
CREATE PROCEDURE [dbo].[rsp_PersonalNewLog]
    @szLoginID     varchar(40) = '',
    @szLoginPW     varchar(40) = '',
    @szServerName  varchar(50) = '',
    @szPersonName  varchar(20) = '',
    @szDstName     varchar(20) = '',
    @szItemUnique  varchar(20) = '',
    @szStartDate   varchar(30) = '',
    @szEndDate     varchar(30) = ''
AS
BEGIN
    SET NOCOUNT ON;
    SELECT 1 WHERE 1 = 0;
END
GO
