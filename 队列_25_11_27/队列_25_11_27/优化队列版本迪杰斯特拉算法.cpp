#include <iostream>          // 标准输入输出流库
#include <string.h>          // C风格字符串处理函数
#include <vector>            // STL向量容器
#include <queue>             // STL队列容器（包含优先队列）
#include <map>               // STL映射容器
#include <algorithm>         // STL算法函数（如reverse）
#include <sstream>           // 字符串流处理
using namespace std;        // 使用标准命名空间，避免写std::前缀

typedef pair<int, int> pii; // 定义pii为pair<int,int>的别名
// first存储距离，second存储结点编号
const int maxn = 110;       // 定义最大结点数为110
const int INF = 0x3f3f3f3f; // 定义无穷大值（十六进制，约10^9）

int t, n;                   // t:测试用例数量，n:每个测试用例的结点数
int g[maxn][maxn];          // 邻接矩阵，存储图的边权值
int last[maxn];             // 前驱数组，记录最短路径中每个结点的前一个结点
int dis[maxn];              // 距离数组，记录起点到各结点的最短距离
int start;                  // 起点编号


//1.
void Dijkstra(int start)
{
    // 创建小根堆优先队列，存储(距离, 结点编号)对
    // greater<pii>确保按距离从小到大排序
    priority_queue<pii, vector<pii>, greater<pii> > q;

    // 初始化距离数组为无穷大
    memset(dis, 0x3f, sizeof(dis));
    // 初始化前驱数组为-1（表示无前驱）
    memset(last, -1, sizeof(last));

    // 起点到自身的距离为0
    dis[start] = 0;
    // 将起点加入优先队列
    q.push(make_pair(0, start));
    // 起点的前驱设为-1（标记起点）
    last[start] = -1;

    // 当队列不为空时循环
    while (!q.empty())
    {
        // 取出距离最小的结点
        pii now = q.top();
        // 从队列中移除该结点
        q.pop();

        // 🔑 关键优化：如果取出的距离不是当前最新距离，说明是过时信息，跳过
        if (now.first != dis[now.second]) continue;

        // 2.遍历所有可能的邻接结点
        for (int i = 0; i < n; i++)
        {
            // 检查now.second到i是否有边（权值>0表示有边）
            if (g[now.second][i] > 0)
            {
                // 计算通过now.second到达i的新距离
                int newDist = dis[now.second] + g[now.second][i];

                // 如果新距离比当前已知距离更短
                if (newDist < dis[i])
                {
                    // 更新最短距离
                    dis[i] = newDist;
                    // 记录i的前驱结点为now.second
                    last[i] = now.second;
                    // 将更新后的结点加入优先队列
                    q.push(make_pair(dis[i], i));
                }
            }
        }
    }
}

// 3.根据结点ID获取显示名称
string getNodeName(int id, const vector<string>& nodes) {
    // 如果nodes为空，说明使用数字编号（如第一组测试数据）
    if (nodes.empty()) {
        // 使用字符串流将数字ID转换为字符串
        stringstream ss;
        ss << id;
        return ss.str();  // 返回数字的字符串形式
    }
    // 否则返回nodes数组中对应位置的节点名称
    return nodes[id];
}

void Output(int start, const vector<string>& nodes)
{
    // 遍历所有结点（除了起点自身）
    for (int i = 0; i < n; i++)
    {
        if (i == start) continue;  // 跳过起点自身，不输出自己到自己的路径

        // 获取起点和终点的显示名称
        string startName = getNodeName(start, nodes);
        string targetName = getNodeName(i, nodes);

        // 输出格式：起点-终点-
        cout << startName << "-" << targetName << "-";

        // 检查是否不可达（距离仍为无穷大）
        if (dis[i] == INF)
        {
            // 没有路径可达，输出-1
            cout << "-1" << endl;
        }
        else
        {
            // 有路径，输出距离和路径信息
            cout << dis[i] << "----[";  // 输出距离和左方括号

            // 🔄 路径回溯：通过前驱数组重建完整路径
            vector<int> path;           // 存储路径的向量
            int cur = i;                // 从终点开始回溯
            while (cur != -1)            // 直到起点（前驱为-1）
            {
                path.push_back(cur);    // 将当前结点加入路径
                cur = last[cur];        // 移动到前驱结点
            }
            reverse(path.begin(), path.end());  // 反转路径，得到从起点到终点的顺序

            // 输出路径中的各个结点
            for (size_t j = 0; j < path.size(); j++)
            {
                if (j > 0) cout << " ";  // 非首个结点前加空格分隔
                cout << getNodeName(path[j], nodes);  // 输出结点名称
            }
            cout << " ]" << endl;  // 输出右方括号和换行
        }
    }
}




int main()
{
    // 读取测试用例数量
    cin >> t;
    // 忽略输入缓冲区中的换行符，避免影响后续读取
    cin.ignore();

    // 处理每个测试用例
    while (t--)
    {
        // 读取当前测试用例的结点数
        cin >> n;

        vector<string> nodes;  // 存储节点名称的向量
        string line;           // 临时存储输入行

        // 读取节点信息行（包含n和所有节点名称）
        getline(cin, line);
        // 创建字符串流来解析该行
        stringstream ss(line);
        string token;          // 临时存储分割出的每个单词

        // 第一个token是n（我们已经读取过了），所以这里跳过
        getline(ss, token, ' '); // 读取并丢弃第一个token（n的值）

        // 继续读取剩余的token（节点名称）
        while (getline(ss, token, ' '))
        {
            nodes.push_back(token);  // 将节点名称加入nodes向量
        }

        // 初始化邻接矩阵为全0
        memset(g, 0, sizeof(g));

        // 读取n×n的邻接矩阵
        for (int i = 0; i < n; i++)
        {
            for (int j = 0; j < n; j++)
            {
                // 读取矩阵中的每个元素（边权值）
                cin >> g[i][j];
            }
        }

        // 读取起点名称
        string startName;
        cin >> startName;
        // 忽略换行符
        cin.ignore();

        // 🎲 确定起点的编号
        start = -1;  // 初始化为-1（未找到）

        // 判断是否有节点名称列表
        if (nodes.empty())
        {
            // 如果没有节点名称，说明是第一组测试数据（纯数字编号）
            start = stoi(startName);  // 将字符串转换为整数
        }
        else
        {
            // 如果有节点名称，说明是第二组测试数据（字母编号）
            // 在nodes数组中查找匹配的节点名称
            for (int i = 0; i < n; i++)
            {
                if (nodes[i] == startName)
                {
                    start = i;      // 找到匹配，记录编号
                    break;          // 退出循环
                }
            }
        }

        // 执行迪杰斯特拉算法计算最短路径
        Dijkstra(start);
        // 输出结果
        Output(start, nodes);
    }

    return 0;  // 程序正常结束
}