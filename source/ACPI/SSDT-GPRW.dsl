DefinitionBlock ("", "SSDT", 2, "HYPE", "GPRW", 0x00000003)
{
    External (XPRW, MethodObj)
    External (_SB_.PCI0.GP17, DeviceObj)
    External (_SB_.PCI0.GP17.XHC0, DeviceObj)
    External (_SB_.PCI0.GP17.XHC1, DeviceObj)
    External (\PEWD, FieldUnitObj)
    External (\PEWS, FieldUnitObj)

    Method (GPRW, 2, NotSerialized)
    {
        If (_OSI ("Darwin"))
        {
            Return (Package (0x02)
            {
                0x6D,
                Zero
            })
        }

        Return (XPRW (Arg0, Arg1))
    }

    Scope (\_SB.PCI0.GP17)
    {
        Method (_S3W, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Return (Zero)
            }
            Return (0x03)
        }

        Method (_DSW, 3, NotSerialized)
        {
        }
    }

    Scope (\_SB.PCI0.GP17.XHC0)
    {
        OperationRegion (PMCR, PCI_Config, 0x54, 0x02)
        Field (PMCR, WordAcc, NoLock, Preserve)
        {
            PMCS,   16
        }

        Method (_S3W, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Return (Zero)
            }
            Return (0x03)
        }

        Method (_DSW, 3, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Local0 = PMCS
                Local0 &= 0xFEFF
                Local0 |= 0x8000
                PMCS = Local0
            }
        }

        Method (_PS0, 0, NotSerialized)
        {
        }

        Method (_PS3, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Local0 = PMCS
                Local0 &= 0xFEFF
                Local0 |= 0x8000
                PMCS = Local0
                \PEWD = One
                \PEWS = One
            }
        }
    }

    Scope (\_SB.PCI0.GP17.XHC1)
    {
        OperationRegion (PMCR, PCI_Config, 0x54, 0x02)
        Field (PMCR, WordAcc, NoLock, Preserve)
        {
            PMCS,   16
        }

        Method (_S3W, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Return (Zero)
            }
            Return (0x03)
        }

        Method (_DSW, 3, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Local0 = PMCS
                Local0 &= 0xFEFF
                Local0 |= 0x8000
                PMCS = Local0
            }
        }

        Method (_PS0, 0, NotSerialized)
        {
        }

        Method (_PS3, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Local0 = PMCS
                Local0 &= 0xFEFF
                Local0 |= 0x8000
                PMCS = Local0
                \PEWD = One
                \PEWS = One
            }
        }
    }
}
