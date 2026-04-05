killall tg_app 2>/dev/null
rmmod tg_module 2>/dev/null
rm -rf /dev/telegram

insmod tg_module.ko || { echo "telegram module not loaded("; exit 1; }

MAJOR=$(awk '$2=="telegram" {print $1}' /proc/devices)

mkdir -p /dev/telegram
mknod /dev/telegram/helper c $MAJOR 0
mknod /dev/telegram/chat_1 c $MAJOR 1
mknod /dev/telegram/chat_2 c $MAJOR 2
mknod /dev/telegram/chat_3 c $MAJOR 3

chmod -R 666 /dev/telegram

./tg_app &
