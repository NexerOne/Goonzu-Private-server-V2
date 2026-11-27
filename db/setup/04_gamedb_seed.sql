-- Step 4: Minimal baseline seed data for GoonzuSpecial01 world startup.
USE [GoonzuSpecial01];
GO

IF OBJECT_ID(N'dbo.tbl_GameTime', N'U') IS NOT NULL
BEGIN
    IF NOT EXISTS (SELECT 1 FROM dbo.tbl_GameTime WHERE reg_seq = 1)
    BEGIN
        INSERT INTO dbo.tbl_GameTime ([reg_seq], [Year], [Month], [Day], [Hour], [Minute])
        VALUES (1, 1600, 1, 1, 12, 0);
    END
END
GO

IF OBJECT_ID(N'dbo.tbl_System', N'U') IS NOT NULL
BEGIN
    IF NOT EXISTS (SELECT 1 FROM dbo.tbl_System)
    BEGIN
        INSERT INTO dbo.tbl_System (
            [LastAssetsUpdateDay], [LastStockDistributionVillageUnique],
            [InstanceProfitVillage], [InstanceProfitMoney], [WorldMoneyPrice],
            [VillageBankruptcyDate], [ServerBufKind], [ForeignMerchantTotalMoney],
            [ForeignMerchantLimitMoney], [FourLeafUnique],
            [ForeignMerchantLimitUpPercent], [ForeignMerchantLimitDownPercent],
            [SystemBuyItemNowMoney], [BalanceCurrency]
        )
        VALUES (0, 0, 0, 0, 10000, 0, 0, 0, 100000000, 0, 0, 0, 0, 0);
    END
END
GO

IF OBJECT_ID(N'dbo.tbla_Dummy150', N'U') IS NOT NULL
   AND OBJECT_ID(N'dbo.rasp_SetServerStartupData', N'P') IS NOT NULL
BEGIN
    IF (SELECT COUNT(*) FROM dbo.tbla_Dummy150) = 0
    BEGIN
        DELETE FROM dbo.tbl_CityHall;
        DELETE FROM dbo.tbl_Village;
        DELETE FROM dbo.tbl_GameTime;
        DELETE FROM dbo.tbl_System;
        BEGIN TRY
            EXEC dbo.rasp_SetServerStartupData;
        END TRY
        BEGIN CATCH
            IF ERROR_MESSAGE() NOT LIKE '%PK_tbla_ReservedName%'
                THROW;
        END CATCH
    END
END
GO

IF OBJECT_ID(N'dbo.tbla_ReservedName', N'U') IS NOT NULL
    DELETE FROM dbo.tbla_ReservedName WHERE [Name] LIKE '%?%';
GO

IF OBJECT_ID(N'dbo.tbl_System', N'U') IS NOT NULL
    UPDATE dbo.tbl_System
    SET [WorldMoneyPrice] = CASE WHEN [WorldMoneyPrice] = 0 THEN 10000 ELSE [WorldMoneyPrice] END,
        [ForeignMerchantLimitMoney] = CASE WHEN [ForeignMerchantLimitMoney] = 0 THEN 100000000 ELSE [ForeignMerchantLimitMoney] END;
GO
