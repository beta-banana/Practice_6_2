"""Генерация отчёта после проверки проекта. Требуется reportlab."""
from pathlib import Path
from reportlab.pdfgen import canvas
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, Table, TableStyle, PageBreak, Image
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.lib import colors
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.enums import TA_LEFT
from xml.sax.saxutils import escape

ROOT=Path(__file__).resolve().parents[1]
FONT=Path('/System/Library/Fonts/Supplemental')
pdfmetrics.registerFont(TTFont('ArialRU',str(FONT/'Arial.ttf')))
pdfmetrics.registerFont(TTFont('ArialRUBold',str(FONT/'Arial Bold.ttf')))
pdfmetrics.registerFontFamily('ArialRU',normal='ArialRU',bold='ArialRUBold')
styles=getSampleStyleSheet()
for key in ['Normal','Title','Heading1','Heading2']:
 styles[key].fontName='ArialRU' if key=='Normal' else 'ArialRUBold'
styles['Normal'].fontSize=10; styles['Normal'].leading=14; styles['Normal'].spaceAfter=7
styles['Title'].fontSize=24; styles['Title'].leading=29; styles['Title'].alignment=TA_LEFT
styles['Heading1'].fontSize=17; styles['Heading1'].leading=21; styles['Heading1'].spaceAfter=12
styles['Heading2'].fontSize=12; styles['Heading2'].leading=16
styles.add(ParagraphStyle('CellRU',fontName='ArialRU',fontSize=8.5,leading=11))
styles.add(ParagraphStyle('CaptionRU',fontName='ArialRU',fontSize=9,leading=12,spaceAfter=9,textColor=colors.HexColor('#496270')))
story=[]
def p(text,style='Normal'): story.append(Paragraph(text,styles[style]))
def table(rows,widths):
 data=[[Paragraph(escape(str(v)),styles['CellRU']) for v in row] for row in rows]
 t=Table(data,colWidths=widths,repeatRows=1,hAlign='LEFT')
 t.setStyle(TableStyle([('BACKGROUND',(0,0),(-1,0),colors.HexColor('#dcece9')),('VALIGN',(0,0),(-1,-1),'TOP'),('LEFTPADDING',(0,0),(-1,-1),7),('RIGHTPADDING',(0,0),(-1,-1),7),('TOPPADDING',(0,0),(-1,-1),6),('BOTTOMPADDING',(0,0),(-1,-1),6),('LINEBELOW',(0,0),(-1,-1),0.4,colors.HexColor('#cdd9de'))]))
 story.append(t); story.append(Spacer(1,10))
def screenshot(name,width,caption):
 path=ROOT/'verification'/name
 img=Image(str(path)); img.drawHeight=img.imageHeight*width/img.imageWidth; img.drawWidth=width
 story.append(img);p(caption,'CaptionRU')
def page():story.append(PageBreak())

tests=(ROOT/'verification/ctest.txt').read_text()
if '100% tests passed, 0 tests failed out of 4' not in tests:
 raise RuntimeError('Для отчёта нужен успешный полный прогон четырёх наборов CTest')

p('Практическое занятие № 6','Title')
p('Надёжность и безопасность НСУ. Вариант 2','Heading2')
p('Дата проверки: 02.12.2026. C++17, Qt 6.11.2, macOS Apple Silicon.')
p('<b>Цель:</b> объединить модель состояний, проверку телеметрии, контроль связи и собственный протокол с подтверждениями команд.')
p('Основа - проект Practical_04_MavlinkGroundStation пользователя. Создан отдельный Practical_06_SafeProtocolStation. Сохранены оформление, график, карта и панель эмулятора; используется один БПЛА.')
p('Структура, которую можно объяснить','Heading2')
table([['Часть','Обязанность'],['Окно','Показать данные, передать действие оператора; без алгоритмов проверок.'],['Станция','Получить пакет, проверить CRC и данные, обновить модель; проверить команду и дождаться ACK.'],['Эмулятор','Имитировать полёт, телеметрию, ACK и ошибки канала.']],[95,410])
p('В network.* находятся модель телеметрии, сетевой менеджер и эмулятор; в safety.* - FlightStateMachine, TelemetryValidator, LinkMonitor и CommandTracker; в myprotocol.* - формат и CRC.')
p('Четыре дополнения варианта 2','Heading2')
table([['Задание','Реализация'],['1. Тайм-аут взлёта','Однократный QTimer 30 с. Нет Cruise - Fault, причина «взлёт не завершён». Выход из Takeoff отменяет таймер.'],['2. Качество данных','Счётчики входных, ошибочных, отклонённых, карантинных и потерянных пакетов; процент отбраковки.'],['3. Команды при Degraded','isCritical(int command): изменения режима запрещены, запрос параметров разрешён.'],['4. Повреждение','Кнопка меняет байт полезной нагрузки после расчёта CRC; приёмник отбрасывает пакет.']],[120,385])
p('Дополнительно сохранён карантин источника на 10 с после трёх ошибок данных подряд: он указан в обязательных интеграционных сценариях.')
page()
p('Протокол и правила безопасности','Heading1')
p('Кадр: magic 0xA6 (1 байт), version (1), len (1), seq (2), sysid (1), msgid (1), checksum (2), затем payload. Заголовок 9 байт; little-endian; одна UDP-датаграмма - один кадр.')
p('CRC-16/CCITT-FALSE: полином 0x1021, начальное значение 0xFFFF. Проверяются байты заголовка без checksum и payload. Контрольный вектор 123456789 даёт 0x29B1. CRC обнаруживает повреждение; криптографической защиты протокол не предоставляет.')
p('Телеметрия содержит время Unix в мс, широту, долготу, высоту, режим и признак отказа датчика. Команды и ACK содержат номер операции: поздний ответ не подтверждает новую команду, повтор не выполняет действие дважды.')
p('Idle → Armed → Takeoff → Cruise → Land → Idle. Ветка возврата: Cruise → Return → Land. Аварийный переход ведёт в Fault, из которого разрешена посадка. Stop также доступен при возврате и посадке, если связь позволяет.')
p('Валидатор: широта ±90°, долгота ±180°, высота 0-5000 м; NaN/Inf запрещены; вертикальная скорость до 15 м/с; возраст измерения не более 2 с. Ошибочный пакет не изменяет модель. Отказ датчика - отдельное событие, вызывающее Fault.')
p('Тишина 1 с: Degraded; 3 с: Lost. После возобновления доверенных данных: Recovering → Normal. В Lost и Recovering команды заблокированы; при устаревшей телеметрии критичные команды также запрещены.')
p('Результаты обязательных проверок','Heading2')
table([['№','Сценарий','Наблюдаемый результат'],['1','Запуск без эмулятора','Idle, Lost; командные кнопки выключены.'],['2','Взлёт из Idle','Модель отклоняет, показывает причину.'],['3','Команда без ACK','Ровно 3 попытки, сообщение об отсутствии ACK.'],['4','Широта 999','Отбраковка; модель сохраняет данные.'],['5','Скачок высоты +800 м','Отбраковка как невозможного скачка.'],['6','3 ошибки подряд','Карантин 10 с; затем приём восстанавливается.'],['7','Остановка передачи','Degraded через 1 с, Lost через 3 с.'],['8','Повреждение байта','Ошибка CRC, счётчик +1, работа продолжается.'],['9','Отказ сенсора','Fault; взлёт запрещён, посадка доступна при Normal.'],['10','Возобновление передачи','Recovering → Normal, разрешённые кнопки включаются.']],[24,158,323])
p('Полный CTest: 4 из 4 наборов пройдены, ошибок нет. Проверки включают реальные UDP-сокеты, ожидание таймера 30 с и действия через виджеты. Лог: verification/ctest.txt. Дополнительно проверены wraparound seq, поздний ACK, отмена таймера, повтор подготовки и посадки после потери ACK, наземный отказ сенсора и устаревшее измерение.','CaptionRU')
page()
p('Полёт и отказ датчика','Heading1')
screenshot('07-flight.png',405,'Рисунок 1. После подтверждения взлёта и набора высоты: Cruise, связь Normal.')
screenshot('02-fault.png',405,'Рисунок 2. Отказ датчика: Fault, взлёт заблокирован, посадка доступна.')
page()
p('Ошибки данных и объяснение результата','Heading1')
screenshot('05-quarantine.png',430,'Рисунок 3. Повреждение CRC и три ошибки координат: счётчики увеличились, источник в карантине.')
p('Как показать работу на защите','Heading2')
p('1. Запустить приложение и вручную включить передачу эмулятора. Выбрать «ACK всегда», нажать «Подготовить» и «Взлёт».')
p('2. Включить повреждение пакета или неверные координаты. Показать, что модель сохраняет корректные значения, а счётчики и журнал фиксируют ошибку.')
p('3. Остановить передачу. Показать доступный запрос параметров в Degraded и блокировку всех команд в Lost. Возобновить передачу.')
p('4. «Задержать взлёт» проверяет тайм-аут 30 с, «Без ACK» - три попытки команды.')
p('Уточнения реализации','Heading2')
p('Откат Takeoff → Armed после отсутствия ACK - служебное событие. Борт мог выполнить команду, поэтому результат считается неопределённым. Повторная подготовка готового борта и посадка на земле безопасно подтверждаются, позволяя продолжить сценарий.')
p('Учебный «Возврат» запускает снижение, «Стоп» фиксирует высоту. Динамика и связь моделируются на одном компьютере. Звуковая подсистема и управление несколькими аппаратами удалены, чтобы сократить структуру.')
p('Вывод','Heading2')
p('Собран единый контур: режим ограничивает действия оператора, валидатор защищает модель, монитор связи ограничивает команды, а протокол обнаруживает повреждения и сопоставляет подтверждения. Требования варианта 2 и обязательные сценарии проверены.')

out=ROOT/'output/pdf/Отчёт.pdf';out.parent.mkdir(parents=True,exist_ok=True)
def footer(c,doc):
 c.saveState();c.setFont('ArialRU',8);c.setFillColor(colors.HexColor('#647784'))
 c.drawString(45,24,'Практика 6 / Вариант 2');c.drawRightString(550,24,str(doc.page));c.restoreState()
SimpleDocTemplate(str(out),pagesize=(595,842),leftMargin=45,rightMargin=45,topMargin=35,bottomMargin=40).build(story,onFirstPage=footer,onLaterPages=footer)
print(out)
