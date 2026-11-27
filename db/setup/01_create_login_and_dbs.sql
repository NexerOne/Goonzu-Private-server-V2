-- Step 1: Create [GZServer] login, databases (GZAccountDB, GoonzuSpecial01, GameLog),
-- database users/roles, and loopback linked servers using SQL Server instance default paths.
USE [master];
GO

IF NOT EXISTS (SELECT 1 FROM sys.server_principals WHERE name = N'GZServer')
BEGIN
    CREATE LOGIN [GZServer] WITH PASSWORD = N'um7aZd/', DEFAULT_DATABASE = [master], CHECK_EXPIRATION = OFF, CHECK_POLICY = OFF;
END
ELSE
BEGIN
    ALTER LOGIN [GZServer] WITH PASSWORD = N'um7aZd/', CHECK_EXPIRATION = OFF, CHECK_POLICY = OFF;
END
GO

DECLARE @DataPath NVARCHAR(260) = CAST(SERVERPROPERTY('InstanceDefaultDataPath') AS NVARCHAR(260));
DECLARE @LogPath  NVARCHAR(260) = CAST(SERVERPROPERTY('InstanceDefaultLogPath') AS NVARCHAR(260));
DECLARE @Sql      NVARCHAR(MAX);

IF DB_ID(N'GZAccountDB') IS NULL
BEGIN
    SET @Sql = N'
    CREATE DATABASE [GZAccountDB]
    ON PRIMARY (
        NAME = N''AccountDB_Data'',
        FILENAME = N''' + @DataPath + N'GZAccountDB.mdf'',
        SIZE = 16MB, MAXSIZE = UNLIMITED, FILEGROWTH = 8MB
    )
    LOG ON (
        NAME = N''AccountDB_Log'',
        FILENAME = N''' + @LogPath + N'GZAccountDB_log.ldf'',
        SIZE = 8MB, MAXSIZE = UNLIMITED, FILEGROWTH = 8MB
    );';
    EXEC (@Sql);
END
GO

ALTER DATABASE [GZAccountDB] SET COMPATIBILITY_LEVEL = 150;
ALTER DATABASE [GZAccountDB] SET ANSI_NULL_DEFAULT OFF;
ALTER DATABASE [GZAccountDB] SET ANSI_NULLS OFF;
ALTER DATABASE [GZAccountDB] SET ANSI_PADDING OFF;
ALTER DATABASE [GZAccountDB] SET ANSI_WARNINGS OFF;
ALTER DATABASE [GZAccountDB] SET ARITHABORT OFF;
ALTER DATABASE [GZAccountDB] SET AUTO_CLOSE OFF;
ALTER DATABASE [GZAccountDB] SET RECOVERY SIMPLE;
ALTER DATABASE [GZAccountDB] SET MULTI_USER;
GO

DECLARE @DataPath NVARCHAR(260) = CAST(SERVERPROPERTY('InstanceDefaultDataPath') AS NVARCHAR(260));
DECLARE @LogPath  NVARCHAR(260) = CAST(SERVERPROPERTY('InstanceDefaultLogPath') AS NVARCHAR(260));
DECLARE @Sql      NVARCHAR(MAX);

IF DB_ID(N'GoonzuSpecial01') IS NULL
BEGIN
    SET @Sql = N'
    CREATE DATABASE [GoonzuSpecial01]
    ON PRIMARY (
        NAME = N''Rich_Data'',
        FILENAME = N''' + @DataPath + N'GoonzuSpecial01.mdf'',
        SIZE = 64MB, MAXSIZE = UNLIMITED, FILEGROWTH = 16MB
    ),
    FILEGROUP [FG_INDEX] (
        NAME = N''RichIndex'',
        FILENAME = N''' + @DataPath + N'GoonzuSpecial01_index.ndf'',
        SIZE = 32MB, MAXSIZE = UNLIMITED, FILEGROWTH = 16MB
    ),
    FILEGROUP [FG_MAIN] (
        NAME = N''RichMain'',
        FILENAME = N''' + @DataPath + N'GoonzuSpecial01_main.ndf'',
        SIZE = 64MB, MAXSIZE = UNLIMITED, FILEGROWTH = 16MB
    )
    LOG ON (
        NAME = N''Rich_Log'',
        FILENAME = N''' + @LogPath + N'GoonzuSpecial01_log.ldf'',
        SIZE = 16MB, MAXSIZE = UNLIMITED, FILEGROWTH = 16MB
    );';
    EXEC (@Sql);
END
GO

ALTER DATABASE [GoonzuSpecial01] SET COMPATIBILITY_LEVEL = 150;
ALTER DATABASE [GoonzuSpecial01] SET ANSI_NULL_DEFAULT OFF;
ALTER DATABASE [GoonzuSpecial01] SET ANSI_NULLS OFF;
ALTER DATABASE [GoonzuSpecial01] SET ANSI_PADDING OFF;
ALTER DATABASE [GoonzuSpecial01] SET ANSI_WARNINGS OFF;
ALTER DATABASE [GoonzuSpecial01] SET ARITHABORT OFF;
ALTER DATABASE [GoonzuSpecial01] SET AUTO_CLOSE OFF;
ALTER DATABASE [GoonzuSpecial01] SET RECOVERY SIMPLE;
ALTER DATABASE [GoonzuSpecial01] SET MULTI_USER;
GO

DECLARE @DataPath NVARCHAR(260) = CAST(SERVERPROPERTY('InstanceDefaultDataPath') AS NVARCHAR(260));
DECLARE @LogPath  NVARCHAR(260) = CAST(SERVERPROPERTY('InstanceDefaultLogPath') AS NVARCHAR(260));
DECLARE @Sql      NVARCHAR(MAX);

IF DB_ID(N'GameLog') IS NULL
BEGIN
    SET @Sql = N'
    CREATE DATABASE [GameLog]
    ON PRIMARY (
        NAME = N''GameLog'',
        FILENAME = N''' + @DataPath + N'GameLog.mdf'',
        SIZE = 16MB, MAXSIZE = UNLIMITED, FILEGROWTH = 8MB
    )
    LOG ON (
        NAME = N''GameLog_log'',
        FILENAME = N''' + @LogPath + N'GameLog_log.ldf'',
        SIZE = 8MB, MAXSIZE = UNLIMITED, FILEGROWTH = 8MB
    );';
    EXEC (@Sql);
END
GO

ALTER DATABASE [GameLog] SET COMPATIBILITY_LEVEL = 150;
ALTER DATABASE [GameLog] SET ANSI_NULL_DEFAULT OFF;
ALTER DATABASE [GameLog] SET ANSI_NULLS OFF;
ALTER DATABASE [GameLog] SET ANSI_PADDING OFF;
ALTER DATABASE [GameLog] SET ANSI_WARNINGS OFF;
ALTER DATABASE [GameLog] SET ARITHABORT OFF;
ALTER DATABASE [GameLog] SET AUTO_CLOSE OFF;
ALTER DATABASE [GameLog] SET RECOVERY SIMPLE;
ALTER DATABASE [GameLog] SET MULTI_USER;
GO

-- Ensure [GZServer] database user and db_owner membership in all 3 databases
USE [GZAccountDB];
GO
IF NOT EXISTS (SELECT 1 FROM sys.database_principals WHERE name = N'GZServer')
    CREATE USER [GZServer] FOR LOGIN [GZServer] WITH DEFAULT_SCHEMA = [dbo];
GO
ALTER ROLE [db_owner] ADD MEMBER [GZServer];
GO

USE [GoonzuSpecial01];
GO
IF NOT EXISTS (SELECT 1 FROM sys.database_principals WHERE name = N'GZServer')
    CREATE USER [GZServer] FOR LOGIN [GZServer] WITH DEFAULT_SCHEMA = [dbo];
GO
ALTER ROLE [db_owner] ADD MEMBER [GZServer];
GO

USE [GameLog];
GO
IF NOT EXISTS (SELECT 1 FROM sys.database_principals WHERE name = N'GZServer')
    CREATE USER [GZServer] FOR LOGIN [GZServer] WITH DEFAULT_SCHEMA = [dbo];
GO
ALTER ROLE [db_owner] ADD MEMBER [GZServer];
GO

-- Configure loopback linked servers for 4-part cross-DB stored procedure calls
USE [master];
GO
DECLARE @srv NVARCHAR(128);
DECLARE @cat NVARCHAR(128);
DECLARE @cur CURSOR;
SET @cur = CURSOR FOR SELECT name FROM (VALUES (N'GZAccountDB'), (N'GameLog'), (N'AccountDB')) AS t(name);
OPEN @cur;
FETCH NEXT FROM @cur INTO @srv;
WHILE @@FETCH_STATUS = 0
BEGIN
    SET @cat = CASE WHEN @srv = N'AccountDB' THEN N'GZAccountDB' ELSE @srv END;
    IF NOT EXISTS (SELECT 1 FROM sys.servers WHERE name = @srv)
    BEGIN
        EXEC master.dbo.sp_addlinkedserver
            @server = @srv,
            @srvproduct = N'',
            @provider = N'MSOLEDBSQL',
            @datasrc = @@SERVERNAME,
            @catalog = @cat;
        EXEC master.dbo.sp_addlinkedsrvlogin
            @rmtsrvname = @srv,
            @useself = N'TRUE';
    END
    EXEC master.dbo.sp_serveroption @server = @srv, @optname = N'rpc', @optvalue = N'true';
    EXEC master.dbo.sp_serveroption @server = @srv, @optname = N'rpc out', @optvalue = N'true';
    FETCH NEXT FROM @cur INTO @srv;
END
CLOSE @cur;
DEALLOCATE @cur;
GO
