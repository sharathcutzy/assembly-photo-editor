from pathlib import Path
from reportlab.pdfgen import canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
import subprocess
from docx import Document
from docx.shared import Pt, Inches, Mm
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.enum.table import WD_TABLE_ALIGNMENT, WD_CELL_VERTICAL_ALIGNMENT
from docx.oxml import OxmlElement
from docx.oxml.ns import qn

root=Path('D:/adldel')
work=root/'build/project-sheet'
for name,filename in [('Arial','arial.ttf'),('Arial-Bold','arialbd.ttf')]:
    pdfmetrics.registerFont(TTFont(name,'C:/Windows/Fonts/'+filename))
diagram_pdf=work/'block-diagram.pdf'
c=canvas.Canvas(str(diagram_pdf),pagesize=(530,270))
c.setLineWidth(.75)

def block(x,y,w,h,lines):
    c.rect(x,y,w,h)
    for i,line in enumerate(lines):
        c.setFont('Arial-Bold' if i==0 else 'Arial',9.1 if i==0 else 8.5)
        c.drawCentredString(x+w/2,y+h/2+(len(lines)-1)*5.5-i*11-3,line)

def route(points,arrow=True):
    p=c.beginPath()
    p.moveTo(*points[0])
    for point in points[1:]:
        p.lineTo(*point)
    c.drawPath(p)
    if arrow:
        a,b=points[-2],points[-1]
        if a[0]==b[0]:
            sign=1 if b[1]>a[1] else -1
            c.line(b[0],b[1],b[0]-2.2,b[1]-sign*5)
            c.line(b[0],b[1],b[0]+2.2,b[1]-sign*5)
        else:
            sign=1 if b[0]>a[0] else -1
            c.line(b[0],b[1],b[0]-sign*5,b[1]-2.2)
            c.line(b[0],b[1],b[0]-sign*5,b[1]+2.2)

block(0,193,140,43,['1. BMP input unit','SDL2 decode to RGB24'])
block(185,193,145,43,['2. Image storage','Original / working / history'])
block(380,193,140,43,['6. Preview and analysis','Original and edited views'])
block(0,113,140,47,['User commands','Settings and rectangle'])
block(185,113,145,47,['3. Selection and control','C editor controller'])
block(380,113,140,47,['7. BMP export unit','Write edited BMP safely'])
block(75,27,175,48,['4. Assembly filter unit','Eight x86-64 NASM filters','Looks combine these filters'])
block(285,27,185,48,['5. Effects and transforms','C effects and image geometry'])

route([(140,214.5),(185,214.5)])
route([(330,214.5),(380,214.5)])
route([(257.5,193),(257.5,160)])
c.setFont('Arial',8)
c.drawString(265,174,'Working pixels')
route([(140,136.5),(185,136.5)])
route([(355,214.5),(355,136.5),(380,136.5)])
c.circle(355,214.5,1.4,stroke=0,fill=1)
route([(257.5,113),(257.5,93),(162.5,93),(162.5,75)])
route([(257.5,93),(377.5,93),(377.5,75)])
c.circle(257.5,93,1.4,stroke=0,fill=1)
route([(162.5,27),(162.5,8),(526,8),(526,254),(290,254),(290,236)])
route([(377.5,27),(377.5,8)],arrow=False)
c.circle(377.5,8,1.4,stroke=0,fill=1)
c.setFont('Arial',8.1)
c.drawString(352,257,'Commit edited frame')
c.save()
subprocess.run(['pdftoppm', '-png', '-r', '216', '-singlefile', str(diagram_pdf),
                str(work/'block-diagram')], check=True)

items=[
('1. BMP Input Unit','SDL2 loads the selected BMP and converts it into an RGB24 surface with red, green and blue bytes for each pixel.'),
('2. Image Storage and History Unit','Separate surfaces hold the original and working images. History snapshots retain pixels, dimensions and selection bounds for Undo and Redo.'),
('3. Selection and Control Unit','The C controller handles commands, filter settings and rectangular selections. It dispatches each operation to the appropriate processing unit.'),
('4. Assembly Filter Unit','NASM routines perform grayscale, inversion, brightness, contrast, sepia, threshold, saturation and posterization. C passes the selected pixel span from each row.'),
('5. Effects and Transform Unit','C implements blur, sharpen, edge detection, emboss and automatic contrast, plus rotation, flipping, cropping and resizing. Looks combine existing NASM filters.'),
('6. Preview and Analysis Unit','SDL2 displays original and edited images. Zoom, pan, comparison wipe, a histogram and pixel RGB values help users inspect their edits.'),
('7. BMP Export Unit','SDL2 encodes the working image as a BMP. The application protects the source and finishes writing before replacing the chosen destination.'),
]
doc=Document()
section=doc.sections[0]
section.page_width=Mm(210)
section.page_height=Mm(297)
section.top_margin=Mm(14)
section.bottom_margin=Mm(13)
section.left_margin=Mm(16)
section.right_margin=Mm(16)
normal=doc.styles['Normal']
normal.font.name='Arial'
normal.font.size=Pt(10)
normal.paragraph_format.line_spacing=1.05
normal.paragraph_format.space_after=Pt(0)
for name in ['Title','Subtitle','Heading 1']:
    st=doc.styles[name]
    st.font.name='Arial'
    st.font.color.rgb=__import__('docx').shared.RGBColor(0,0,0)
    for attr in ['asciiTheme','hAnsiTheme','eastAsiaTheme','cstheme']:
        fonts=st.element.xpath('./w:rPr/w:rFonts')
        if fonts:
            fonts[0].attrib.pop(qn('w:'+attr),None)
title=doc.add_paragraph()
title.alignment=WD_ALIGN_PARAGRAPH.CENTER
title.paragraph_format.space_after=Pt(3)
r=title.add_run('ASSEMBLY PHOTO EDITOR')
r.bold=True
r.font.size=Pt(18)
sub=doc.add_paragraph('With x86-64 NASM Filters and Selective Image Editing')
sub.alignment=WD_ALIGN_PARAGRAPH.CENTER
sub.paragraph_format.space_after=Pt(15)
sub.runs[0].font.size=Pt(10.5)

def heading(text):
    p=doc.add_paragraph()
    p.paragraph_format.space_after=Pt(8)
    p.paragraph_format.keep_with_next=True
    r=p.add_run(text)
    r.bold=True
    r.font.size=Pt(12)
    return p

heading('BLOCK DIAGRAM')
p=doc.add_paragraph()
p.paragraph_format.space_after=Pt(12)
p.add_run().add_picture(str(work/'block-diagram.png'),width=Mm(178))
heading('DESCRIPTION')
table=doc.add_table(rows=0,cols=2)
table.alignment=WD_TABLE_ALIGNMENT.CENTER
table.autofit=False
table.columns[0].width=Mm(54)
table.columns[1].width=Mm(124)
pr=table._tbl.tblPr
borders=OxmlElement('w:tblBorders')
for side in ['top','left','bottom','right','insideH','insideV']:
    el=OxmlElement('w:'+side)
    el.set(qn('w:val'),'nil')
    borders.append(el)
pr.append(borders)
margins=OxmlElement('w:tblCellMar')
for name,value in [('top','45'),('left','0'),('bottom','45'),('right','90')]:
    el=OxmlElement('w:'+name)
    el.set(qn('w:w'),value)
    el.set(qn('w:type'),'dxa')
    margins.append(el)
pr.append(margins)
for label,text in items:
    row=table.add_row()
    row.cells[0].width=Mm(54)
    row.cells[1].width=Mm(124)
    for cell,value,bold in [(row.cells[0],label,True),(row.cells[1],text,False)]:
        cell.vertical_alignment=WD_CELL_VERTICAL_ALIGNMENT.TOP
        p=cell.paragraphs[0]
        p.paragraph_format.line_spacing=1.04
        p.paragraph_format.space_after=Pt(0)
        r=p.add_run(value)
        r.bold=bold
        r.font.size=Pt(9.6)
    keep=OxmlElement('w:cantSplit')
    row._tr.get_or_add_trPr().append(keep)
note=doc.add_paragraph()
note.paragraph_format.space_before=Pt(9)
note.paragraph_format.line_spacing=1.05
r=note.add_run('Logisim companion. ')
r.bold=True
r=note.add_run('A separate circuit demonstrates inversion and mean grayscale using logic gates, adders and a divider. Python transfers pixels between BMP files and the simulated circuit.')
for r in note.runs:
    r.font.size=Pt(9)
doc.core_properties.title='Assembly Photo Editor - Block Diagram and Description'
doc.core_properties.subject='CS234AI project system design'
doc.core_properties.author='Sharath Shivaraju, Poorna Tejas C, Saketh Kothapalli, Surya M B'
doc.save(root/'Assembly_Photo_Editor_Block_Diagram.docx')
print(root/'Assembly_Photo_Editor_Block_Diagram.docx')
