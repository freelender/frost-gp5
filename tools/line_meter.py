"""Read-only 0x7f3b line-output status codec. Caller supplies transport; no IO."""
import struct

COMMAND=0x7f3b
CAP_Q16=65536
LEGACY_CAP_Q16=16384
FLAGS={1:'numeric',2:'rail',4:'level',8:'route',16:'late',32:'invalid'}

def request(token=1,version=1):
    if type(token) is not int or not 1<=token<=0xffffffff:raise ValueError('invalid line status token')
    if version not in (1,2,3):raise ValueError('unsupported line status version')
    return struct.pack('<HHII',COMMAND,12,version,token)

def decode(data,token):
    if len(data) not in (48,64,92):raise ValueError('invalid line status reply length')
    values=struct.unpack('<HH%dI'%(len(data)//4-1),data)
    cmd,n,version,actual,status=values[:5]
    expected_version={48:1,64:2,92:3}[len(data)]
    if (cmd,n,version,actual,status)!=(COMMAND,len(data),expected_version,token,0):
        raise ValueError('line status reply rejected or mismatched')
    mode,cap,gain,flags,faults,requested,source,closed=values[5:13]
    if mode not in (0,1) or source not in (1,2) or closed not in (0,1) or flags&~63:
        raise ValueError('invalid line status observation')
    if mode==0 and (cap or gain or flags or requested or not closed):raise ValueError('muted profile reported line state')
    if mode==1 and (cap not in (LEGACY_CAP_Q16,CAP_Q16) or gain>cap or closed!=(1 if flags or not gain else 0)):
        raise ValueError('line status violates cap/closed contract')
    result=dict(mode='line-test' if mode else 'muted',cap_q16=cap,gain_q16=gain,flags=flags,
                flag_names=[v for k,v in FLAGS.items() if flags&k],chain_faults=faults,
                last_requested_q16=requested,source='synthetic' if source==1 else 'platform-mono',closed=bool(closed))
    if version>=2:
        stage,index,left_bits,right_bits=values[13:17]
        if stage not in (0,1,2) or index>=64 or (stage==0 and (index or left_bits or right_bits)):
            raise ValueError('invalid line fault sample')
        result['invalid_sample']=dict(stage={0:'none',1:'media-mix',2:'output-boundary'}[stage],
            index=index,left_bits=left_bits,right_bits=right_bits,
            left=struct.unpack('<f',struct.pack('<I',left_bits))[0],
            right=struct.unpack('<f',struct.pack('<I',right_bits))[0])
    if version==3:
        found,index,wet_bits,side_bits,left_bits,right_bits,side_used=values[17:24]
        if found not in (0,1) or index>=64 or side_used not in (0,1) or (not found and (index or wet_bits or side_bits or left_bits or right_bits or side_used)):
            raise ValueError('invalid process sample')
        result['process_sample']=dict(found=bool(found),index=index,wet_bits=wet_bits,side_bits=side_bits,
            left_bits=left_bits,right_bits=right_bits,side_used=bool(side_used),
            wet=struct.unpack('<f',struct.pack('<I',wet_bits))[0],
            side=struct.unpack('<f',struct.pack('<I',side_bits))[0],
            left=struct.unpack('<f',struct.pack('<I',left_bits))[0],
            right=struct.unpack('<f',struct.pack('<I',right_bits))[0])
    return result

def read(exchange,token=1):
    """Read the newest sample diagnostics supported by the DSP; never retry mutations."""
    data=exchange(request(token,3))
    for version in (3,2):
        if len(data)==48:
            reply=struct.unpack('<HH11I',data)
            if reply[0]==COMMAND and reply[1]==48 and reply[2]==1 and reply[3]==token and reply[4]==3:
                data=exchange(request(token,version-1))
                continue
        break
    return decode(data,token)
