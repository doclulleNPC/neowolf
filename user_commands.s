;;; neowolf — user sound commands for the nullsound driver.
;;; Plays Wolfenstein 3D digitized SFX (ADPCM-A) on the YM2610.
;;; The 68k triggers a command by writing its number to REG_SOUND (0x320000).
        .include "helpers.inc"
        .area   CODE

cmd_jmptable::
        ;; common/reserved sound commands (0..3)
        jp      snd_command_unused
        jp      snd_command_01_prepare_for_rom_switch
        jp      snd_command_unused
        jp      snd_command_03_reset_driver
        ;; neowolf SFX commands (4..11)
        jp      snd_cmd_04_gunshot
        jp      snd_cmd_05_machinegun
        jp      snd_cmd_06_alert
        jp      snd_cmd_07_dogbark
        jp      snd_cmd_08_death1
        jp      snd_cmd_09_death2
        jp      snd_cmd_10_door
        jp      snd_cmd_11_pickup
        init_unused_cmd_jmptable


snd_cmd_04_gunshot:
        ld      ix, #adpcm_a_gunshot
        call    snd_adpcm_a_play
        ret
snd_cmd_05_machinegun:
        ld      ix, #adpcm_a_machinegun
        call    snd_adpcm_a_play
        ret
snd_cmd_06_alert:
        ld      ix, #adpcm_a_alert
        call    snd_adpcm_a_play
        ret
snd_cmd_07_dogbark:
        ld      ix, #adpcm_a_dogbark
        call    snd_adpcm_a_play
        ret
snd_cmd_08_death1:
        ld      ix, #adpcm_a_death1
        call    snd_adpcm_a_play
        ret
snd_cmd_09_death2:
        ld      ix, #adpcm_a_death2
        call    snd_adpcm_a_play
        ret
snd_cmd_10_door:
        ld      ix, #adpcm_a_door
        call    snd_adpcm_a_play
        ret
snd_cmd_11_pickup:
        ld      ix, #adpcm_a_pickup
        call    snd_adpcm_a_play
        ret


;;; ADPCM-A sample descriptors
;;; 7 bytes: start>>8 (lsb,msb), stop>>8 (lsb,msb), channel idx, l/r+vol, channel bit
        .include "assets/samples.inc"

adpcm_a_gunshot:
        .db     GUNSHOT_START_LSB
        .db     GUNSHOT_START_MSB
        .db     GUNSHOT_STOP_LSB
        .db     GUNSHOT_STOP_MSB
        .db     0
        .db     0xdf
        .db     0x01
adpcm_a_machinegun:
        .db     MACHINEGUN_START_LSB
        .db     MACHINEGUN_START_MSB
        .db     MACHINEGUN_STOP_LSB
        .db     MACHINEGUN_STOP_MSB
        .db     0
        .db     0xdf
        .db     0x01
adpcm_a_alert:
        .db     ALERT_START_LSB
        .db     ALERT_START_MSB
        .db     ALERT_STOP_LSB
        .db     ALERT_STOP_MSB
        .db     1
        .db     0xdf
        .db     0x02
adpcm_a_dogbark:
        .db     DOGBARK_START_LSB
        .db     DOGBARK_START_MSB
        .db     DOGBARK_STOP_LSB
        .db     DOGBARK_STOP_MSB
        .db     1
        .db     0xdf
        .db     0x02
adpcm_a_death1:
        .db     DEATH1_START_LSB
        .db     DEATH1_START_MSB
        .db     DEATH1_STOP_LSB
        .db     DEATH1_STOP_MSB
        .db     2
        .db     0xdf
        .db     0x04
adpcm_a_death2:
        .db     DEATH2_START_LSB
        .db     DEATH2_START_MSB
        .db     DEATH2_STOP_LSB
        .db     DEATH2_STOP_MSB
        .db     2
        .db     0xdf
        .db     0x04
adpcm_a_door:
        .db     DOOR_START_LSB
        .db     DOOR_START_MSB
        .db     DOOR_STOP_LSB
        .db     DOOR_STOP_MSB
        .db     3
        .db     0xdf
        .db     0x08
adpcm_a_pickup:
        .db     PICKUP_START_LSB
        .db     PICKUP_START_MSB
        .db     PICKUP_STOP_LSB
        .db     PICKUP_STOP_MSB
        .db     4
        .db     0xdf
        .db     0x10
