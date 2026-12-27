// Keeps advertising away: the hidden browser asks a small rule file which way to take to each server.
// For the names in ads.txt the way leads here, and here it ends. Nothing about pages leaves this PC.
using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;

namespace PhoneBrowser
{
    public class Ads
    {
        readonly HashSet<string> names = new HashSet<string>(); readonly TcpListener listener; readonly byte[] rules;
        public int Stopped;
        public string Address { get { return "http://127.0.0.1:" + ((IPEndPoint)listener.LocalEndpoint).Port + "/rules.pac"; } }

        public Ads(string file)
        {
            StringBuilder b = new StringBuilder("var L=\"");
            foreach (string l in File.ReadAllLines(file))
            {
                string t = l.Trim().ToLowerInvariant(); if (t == "" || t[0] == '#' || t.IndexOfAny(new char[] { '"', '\\', ' ' }) >= 0) continue;
                if (names.Add(t)) b.Append(t).Append(' ');
            }
            listener = new TcpListener(IPAddress.Loopback, 0); listener.Start();
            b.Append("\".split(' '),S={},i;for(i=0;i<L.length;i++)if(L[i])S[L[i]]=1;L=null;\n" +
                "function FindProxyForURL(u,h){h=h.toLowerCase();if(h=='localhost'||h=='127.0.0.1')return'DIRECT';" +
                "for(var p=h;p.indexOf('.')>0;p=p.substring(p.indexOf('.')+1))if(S.hasOwnProperty(p))return'PROXY 127.0.0.1:" + ((IPEndPoint)listener.LocalEndpoint).Port + "';return'" + Usual() + "'}");
            rules = Encoding.ASCII.GetBytes(b.ToString());
            Thread w = new Thread(Serve); w.IsBackground = true; w.Start();
        }
        // The way this PC takes by itself, when it has a proxy
        static string Usual()
        {
            try
            {
                Uri to = new Uri("https://example.com/"); IWebProxy p = WebRequest.GetSystemWebProxy(); Uri u = p.GetProxy(to);
                if (u != null && !p.IsBypassed(to) && u.Host != to.Host) return "PROXY " + u.Host + ":" + u.Port + "; DIRECT";
            }
            catch { }
            return "DIRECT";
        }
        public bool Has(string host)
        {
            for (string p = (host ?? "").ToLowerInvariant(); p.IndexOf('.') > 0; p = p.Substring(p.IndexOf('.') + 1)) if (names.Contains(p)) return true;
            return false;
        }
        void Serve()
        {
            while (true)
            {
                TcpClient c; try { c = listener.AcceptTcpClient(); } catch { return; }
                ThreadPool.QueueUserWorkItem(delegate { Answer(c); });
            }
        }
        void Answer(TcpClient c)
        {
            try
            {
                using (c)
                {
                    c.ReceiveTimeout = c.SendTimeout = 5000; NetworkStream s = c.GetStream(); byte[] b = new byte[8192]; int n = 0;
                    while (n < b.Length)
                    {
                        int k = s.Read(b, n, b.Length - n); if (k <= 0) return; n += k;
                        if (Encoding.ASCII.GetString(b, 0, n).IndexOf("\r\n\r\n") >= 0) break;
                    }
                    bool ask = Encoding.ASCII.GetString(b, 0, Math.Min(n, 40)).StartsWith("GET /rules.pac"); byte[] d = ask ? rules : new byte[0]; if (!ask) Interlocked.Increment(ref Stopped);
                    byte[] h = Encoding.ASCII.GetBytes("HTTP/1.1 " + (ask ? "200 OK\r\nContent-Type: application/x-ns-proxy-autoconfig" : "403 Advertising") + "\r\nContent-Length: " + d.Length + "\r\nConnection: close\r\n\r\n");
                    s.Write(h, 0, h.Length); s.Write(d, 0, d.Length); s.Flush();
                }
            }
            catch { }
        }
        public void Close() { try { listener.Stop(); } catch { } }
    }
}
