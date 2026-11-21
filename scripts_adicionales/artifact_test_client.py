#!/usr/bin/env python3
"""Explicit LAN testing helper; no automatic fallback for failed authentication."""
import argparse,json,urllib.request,urllib.parse

def request_function(base, function, token=None, pair=False):
    base=base.rstrip('/')
    if not base.startswith(('http://','https://')): raise ValueError('Include http:// or https://')
    if pair:
        with urllib.request.urlopen(base+'/test/token',timeout=10) as response:
            token=json.load(response)['token']
    if not token: raise ValueError('Supply token or explicitly enable test pairing')
    req=urllib.request.Request(base+'/handshake',headers={'Authorization':'Bearer '+token})
    with urllib.request.urlopen(req,timeout=10) as response:
        handshake=json.load(response)
    if handshake.get('status')!='ready' or handshake.get('protocol')!='bue-artifact-1':
        raise ValueError('Server handshake failed')
    token=handshake['token']
    endpoint={'manifest':'/manifest','app-hub':'/catalog'}.get(function)
    if not endpoint: raise ValueError('Function must be manifest or app-hub')
    req=urllib.request.Request(base+endpoint,headers={'Authorization':'Bearer '+token})
    with urllib.request.urlopen(req,timeout=15) as response: return response.read()

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('url');p.add_argument('function',choices=['manifest','app-hub'])
    p.add_argument('--token');p.add_argument('--pair',action='store_true');a=p.parse_args()
    print(request_function(a.url,a.function,a.token,a.pair).decode())
