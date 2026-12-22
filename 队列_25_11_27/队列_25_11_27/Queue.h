#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include<stdlib.h>
#include<stdio.h>

//一定要记得free！！！




/*思考“队列”这个数据结构, 首先我们已知它的特性“逻辑结构上是连续的（线性表），同时，进出元素时是遵循“先进先出（FIFO）”的规则”。
 欸，那我们再想一下，能否用我们以前学过的入门“数据结构”来实现它呢？比如，顺序表，链表；那接着分析
a.逻辑结构连续------------------那是不是意味着我们基于“顺序表”和“链表”来实现“队列”都可以。
b.进出元素是遵循“FIFO”；那是不是就意味着这个“数据结构（容器）”它在进出管理元素时：只能操作“头元素（front）和尾元素（back）”；
那再联想一下：假如我要用这个“数据结构（容器）”来管理大量数据时，是不是就意味着我需要经常“头删，尾插（即 FIFO）”,那如果是这样，
我们是不是就可以不需要考虑“动态数组”或者“静态数组”了，因为它们2个 尾插、尾删 很方便；但是 头插、头删 就不方便了。
而由于“队列Queue”的限制，我们要经常“对头 和 对尾进行 同时操作”，
所以，我们现在就可以基本确立,我们要选择在存储时“物理结构”更灵活的“链表List”。”

那好了，经过我们的推理，我们已确立“队列Queue”是站在“链表List”这个巨人的肩膀上实现的！
*/



//定义节点ListNode
typedef int QDataType;
typedef struct QListNode
{
	QDataType val;
	struct QListNode* next;
}QNode;

/*定义队列, "队列"用一个结构体“Queue”来维护
结构体“Queue”里的 head 和 tail 分别指向“Queue”的 队首 和 队尾。
size 来存队列中有多少个元素”*/
typedef struct Queue {
	QNode * head;
	QNode* tail;
	int size;
}Queue;

//1.初始化
void QueueInit(Queue* pq);


//2.队尾入队列
void QueuePush(Queue* pq, QDataType val);

//3.队头出队列
void QueuePop(Queue* pq);


//4.获取队列头部元素
QDataType Queuefront(Queue * pq);

//5.获取队列尾部元素
QDataType Queueback(Queue * pq);



//6. 获取队列中有效元素个数 
int QueueSize(Queue* pq);


//7. 检测队列是否为空，如果为空返回非零结果，如果非空返回0 
int QueueEmpty(Queue* pq);


//8.销毁队列
void QueueDestroy(Queue* pq);