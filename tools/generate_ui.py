"""Generate the editable VSTGUI resource. Run only when changing the layout."""
from pathlib import Path
import xml.etree.ElementTree as ET

root = ET.Element('vstgui-ui-description', version='1')
def node(parent, element, **attrs):
    return ET.SubElement(parent, element, {k.replace('_', '-'): str(v) for k, v in attrs.items()})
colors = node(root, 'colors')
for name, rgba in {'Blue':'#000affff', 'Black':'#0a0e18ff', 'White':'#ffffffff',
                   'Text':'#e6ecf5ff', 'Cyan':'#54ffeaff', 'Orange':'#ffa24cff',
                   'Violet':'#ba9cffff', 'Grey':'#46536aff', 'Transparent':'#00000000'}.items():
    node(colors, 'color', name=name, rgba=rgba)
gradients = node(root, 'gradients')
for name, rgba in [('RateModeNormal','#0a0e18ff'),('RateModeSelected','#ba9cffff')]:
    gradient = node(gradients, 'gradient', name=name)
    node(gradient, 'color-stop', rgba=rgba, start=0)
    node(gradient, 'color-stop', rgba=rgba, start=1)
fonts = node(root, 'fonts')
for name, size, bold in [('Default',12,'false'),('Small',11,'false'),('Title',26,'true'),('Section',14,'true')]:
    node(fonts, 'font', name=name, font_name='Arial', size=size, bold=bold)
bitmaps = node(root,'bitmaps')
node(bitmaps,'bitmap',name='LogoAnim',path='logo_strip.png', multiframe_num_frames=30,
     mulitframe_frames_per_row=30,multiframe_size='80, 60')
tags = node(root, 'control-tags')
names = ['Rate','Shape','LevelStart','LevelEnd','LevelBars','TimeStart','TimeEnd',
         'TimeBars','Retrigger','TriggerSource','Trigger','WetDry','Bypass','RateEnd','RateBars',
         'LevelPingPong','TimePingPong','RatePingPong','RateMode','RateTimeStart','RateTimeEnd']
for i, name in enumerate(names): node(tags,'control-tag',name=name,tag=i)
for i, name in enumerate(['CurrentLevel','CurrentTime','LevelProgress','TimeProgress','Status','CurrentRate','RateProgress','MidiNote','MidiCount','CurrentRateTime'],100):
    node(tags,'control-tag',name=name,tag=i)
view = node(root, 'template', name='view', **{'class':'CViewContainer'},
            origin='0, 0',size='1000, 610',background_color='Blue',transparent='false')
def add(cls, x,y,w,h, parent=None, **attrs):
    return node(view if parent is None else parent,'view', **{'class':cls}, origin=f'{x}, {y}',size=f'{w}, {h}',**attrs)
def label(text,x,y,w,h=20,font='Default',color='Text',back='Transparent',align='left',parent=None):
    add('CTextLabel',x,y,w,h,title=text,font=font,font_color=color,back_color=back,
        frame_color='Transparent',style_no_frame='true',text_alignment=align,
        transparent='true' if back=='Transparent' else 'false',mouse_enabled='false',parent=parent)
def slider(tag,x,y,w,color='Cyan'):
    add('CSlider',x,y,w,20,control_tag=tag,orientation='horizontal',draw_back='true',
        draw_back_color='Black',draw_frame='true',draw_frame_color='Grey',draw_value='true',
        draw_value_color=color,mode='free click',frame_width=1,wants_focus='true',
        min_value=0,max_value=1,default_value=0,wheel_inc_value=0.01)
def value(tag,x,y,w=72,parent=None):
    add('CTextEdit',x,y,w,24,control_tag=tag,font='Default',font_color='Text',back_color='Black',
        frame_color='Grey',frame_width=1,text_alignment='center',wants_focus='true',value_precision=2,parent=parent)
def toggle(tag,title,x,y,w):
    add('CCheckBox',x,y,w,24,control_tag=tag,title=title,font='Default',font_color='Text',
        boxfill_color='Black',boxframe_color='Text',checkmark_color='Cyan',wants_focus='true')
def menu(tag,x,y,w,parent=None):
    add('COptionMenu',x,y,w,26,control_tag=tag,font='Default',font_color='Text',
        back_color='Black',frame_color='Grey',text_alignment='center',wants_focus='true',parent=parent)

add('CViewContainer',0,0,1000,86,background_color='White',transparent='false')
add('CAutoAnimation',12,12,80,60,bitmap='LogoAnim',animation_time=80,
    min_value=0,max_value=30,transparent='true',mouse_enabled='false')
label('CUTTER',110,12,230,34,'Title','Black')
label('RHYTHMIC TREMOLO',112,49,295,18,'Small','Grey')
label('VirtualRobot',808,15,166,22,'Section','Black',align='right')
label('0.5.0',890,48,84,18,'Small','Grey',align='right')
label('SQUARE',24,102,60,20,'Small')
slider('Shape',88,101,320)
label('SINE',418,102,36,20,'Small')
value('Shape',464,99,65)
label('%',535,102,16)
add('CView',574,97,295,30,custom_view_name='MidiMonitor',mouse_enabled='false')
add('CView',24,123,500,18,custom_view_name='RatePreviewHeading',mouse_enabled='false')
toggle('Bypass','Bypass',877,101,104)
add('CView',24,142,952,128,custom_view_name='CutterPreview',mouse_enabled='false')
label('LEVEL',24,288,175,22,'Section','Cyan')
label('DUTY',348,288,240,22,'Section','Orange')
label('RATE',672,288,240,22,'Section','Violet')
add('CSegmentButton',843,286,132,26,control_tag='RateMode',segment_names='SYNC,TIME',style='horizontal',
    font='Default',text_color='Text',text_color_highlighted='Black',frame_color='Grey',frame_width=1,
    gradient='RateModeNormal',gradient_highlighted='RateModeSelected',round_radius=0,wants_focus='true')
label('100% = full silence',24,312,310,18,'Small')
label('Portion of each cycle muted',348,312,300,18,'Small')
label('Cycle length: smooth start-to-end sweep',672,312,305,18,'Small')
for x,prefix,color in [(24,'Level','Cyan'),(348,'Time','Orange')]:
    for y,caption,suffix in [(346,'Start','Start'),(382,'End','End')]:
        label(caption,x,y,42)
        slider(prefix+suffix,x+48,y,130,color)
        value(prefix+suffix,x+188,y-2,76)
        label('%',x+270,y,16)
    label('Fade',x,420,42)
    value(prefix+'Bars',x+48,418,72)
    label('bars',x+126,420,32)
    label('Now',x+158,420,30)
    add('CParamDisplay',x+188,418,76,24,control_tag='Current'+prefix,
        font='Default',font_color=color,back_color='Black',frame_color='Grey',text_alignment='center',value_precision=1)
    label('%',x+270,420,16)
label('Start',672,346,42)
label('End',672,382,42)
rate_inputs=add('CViewContainer',720,342,255,62,custom_view_name='RateInputs',transparent='true')
menu('Rate',0,0,255,parent=rate_inputs)
menu('RateEnd',0,36,255,parent=rate_inputs)
value('RateTimeStart',0,0,215,parent=rate_inputs)
value('RateTimeEnd',0,36,215,parent=rate_inputs)
label('ms',223,2,30,parent=rate_inputs)
label('ms',223,38,30,parent=rate_inputs)
label('Fade',672,420,42)
value('RateBars',720,418,72)
label('bars',798,420,32)
label('Now',830,420,30)
rate_now=add('CViewContainer',860,418,115,24,custom_view_name='RateInputs',transparent='true')
add('CParamDisplay',0,0,115,24,control_tag='CurrentRate',font='Default',parent=rate_now,
    font_color='Violet',back_color='Black',frame_color='Grey',text_alignment='center')
add('CParamDisplay',0,0,82,24,control_tag='CurrentRateTime',font='Default',parent=rate_now,
    font_color='Violet',back_color='Black',frame_color='Grey',text_alignment='center',value_precision=2)
label('ms',88,2,27,parent=rate_now)
for x,prefix,color in [(24,'Level','Cyan'),(348,'Time','Orange'),(672,'Rate','Violet')]:
    toggle(prefix+'PingPong','Ping-Pong',x,452,110)
label('TRIGGER',24,509,64)
menu('TriggerSource',94,505,130)
toggle('Retrigger','Retrigger / loop fades',246,506,220)
add('CTextButton',488,505,100,27,control_tag='Trigger',title='TRIGGER',font='Default',
    text_color='Cyan',text_color_highlighted='Black',frame_color='Grey',frame_color_highlighted='Cyan',
    kick_style='true',round_radius=0,wants_focus='true',gradient_start_color='Black',
    gradient_end_color='Black',gradient_start_color_highlighted='Cyan',gradient_end_color_highlighted='Cyan')
label('WET',742,510,36,20,'Small')
slider('WetDry',782,508,194)
add('CView',24,547,950,54,custom_view_name='TriggerHelp',mouse_enabled='false')
ET.indent(root,space='  ')
output=Path(__file__).resolve().parents[1]/'vst3'/'cutter.uidesc'
ET.ElementTree(root).write(output,encoding='utf-8',xml_declaration=True)
print(output)
