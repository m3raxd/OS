filler = b"A" * 8                                   # 8 байт-заполнителя, любые
target_address = bytes([0xB7, 0x10, 0x40, 0x00])    # адрес ветки "OK", little-endian
newline = b"\r\n"                                     # чтобы scanf("%s", ...) закончил чтение

payload = filler + target_address + newline

with open("payload.bin", "wb") as f:
    f.write(payload)

print("Создан payload.bin")
print("Байты (hex):", payload.hex(" "))
print("Длина:", len(payload), "байт")
print()
print("Теперь в cmd (НЕ PowerShell) выполнить:")
print("    CRACK103m.exe < payload.bin")