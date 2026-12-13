using System;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Reflection;
using System.Runtime.Serialization;
using System.Runtime.Serialization.Json;
using System.Security.Cryptography;
using System.Threading.Tasks;

namespace PRDemoViewer
{
    // A version on GitHub newer than this one. Looking for it sends nothing about the player, and
    // nothing is downloaded until they ask for it.
    sealed class Update
    {
        const string Repository = "samussd/PR-Demo-Viewer";
        const string Setup = "PR-Demo-Viewer-Setup.exe";
        const string Api = "https://api.github.com/repos/" + Repository + "/releases/latest";
        const string Releases = "https://github.com/" + Repository + "/releases/";
        public const string Page = Releases + "latest";
        public static readonly Version Current = Assembly.GetExecutingAssembly().GetName().Version;

        static readonly HttpClient web = Web();
        string tag, hash;

        public string Version => tag.TrimStart('v');
        // Only a file that can be checked is ever run.
        public bool HasInstaller => hash != null;

        static HttpClient Web()
        {
            var client = new HttpClient { Timeout = TimeSpan.FromMinutes(10), MaxResponseContentBufferSize = 200 << 20 };
            client.DefaultRequestHeaders.Add("User-Agent", "PR-Demo-Viewer");      // GitHub refuses a request without one
            return client;
        }

        // GitHub's answer, as far as it matters here.
        [DataContract]
        sealed class Release
        {
            [DataMember] public string tag_name { get; set; }
            [DataMember] public Asset[] assets { get; set; }
        }

        [DataContract]
        sealed class Asset
        {
            [DataMember] public string name { get; set; }
            [DataMember] public string digest { get; set; }      // "sha256:" and the hash in hexadecimal
        }

        // Null when there is none, and when GitHub cannot be reached: the program works the same without it.
        public static async Task<Update> Find()
        {
            try
            {
                Release release;
                using (Stream answer = await web.GetStreamAsync(Api))
                    release = (Release)new DataContractJsonSerializer(typeof(Release)).ReadObject(answer);
                var update = new Update { tag = release.tag_name };
                if (!System.Version.TryParse(update.Version, out Version version) || version <= Current) return null;
                string digest = release.assets.FirstOrDefault(f => f.name == Setup)?.digest;
                if (digest != null && digest.StartsWith("sha256:")) update.hash = digest.Substring(7);
                return update;
            }
            catch (Exception)
            {
                return null;
            }
        }

        // Where the installer goes. The program empties it each time it opens.
        public static string Folder(string data) => Path.Combine(data, "update");

        // Downloads the installer and returns its path, once it has the hash GitHub published with it.
        public async Task<string> Download(string data)
        {
            byte[] installer = await web.GetByteArrayAsync(Releases + "download/" + tag + "/" + Setup);
            using (var sha = SHA256.Create())
                if (!BitConverter.ToString(sha.ComputeHash(installer)).Replace("-", "").Equals(hash, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("the installer does not have the hash GitHub gives for it");
            Directory.CreateDirectory(Folder(data));
            string path = Path.Combine(Folder(data), Setup);
            File.WriteAllBytes(path, installer);
            return path;
        }
    }
}
