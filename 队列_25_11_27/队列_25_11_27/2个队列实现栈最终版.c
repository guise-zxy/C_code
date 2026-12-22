#define _CRT_SECURE_NO_WARNINGS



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
    QNode* head;
    QNode* tail;
    int size;
}Queue;

//1.初始化
void QueueInit(Queue* pq)
{
    assert(pq);
    pq->head = pq->tail = NULL;
    pq->size = 0;
}


//2.队尾插入 
void QueuePush(Queue* pq, QDataType x)
{
    assert(pq);
    //assert(pq->head);
    QNode* newnode = (QNode*)malloc(sizeof(QNode));          //创建要插入的值为 value 的节点node
    if (newnode == NULL)
    {
        printf("malloc failed!\n");
        return;
    }
    newnode->val = x;
    newnode->next = NULL;



    if (pq->head == NULL)                                 //此时“队列”没有一个元素，head和tail都为NULL，即head和tail都需要从NULL被修改为newnode
    {
        pq->head = pq->tail = newnode;
    }
    else                                                  //“队列”里元素，只用改变tail
    {
        pq->tail->next = newnode;
        pq->tail = newnode;

    }
    pq->size++;
}



//3.队头删除  注意：“队列”只能从队头出
void QueuePop(Queue* pq)
{
    assert(pq);
    assert(pq->head);
    assert(pq->size != 0);
    /*pq->head = pq->head->next;*/

    /*为什么要分队列“只有一个节点”和“有多个节点"来处理？？？
    因为只有一个节点的时候，head和tail的指向都要更改，指向NULL,否则tail为野指针了！！！
    而 else 分支里的只会处理 head。 所以，为了处理这种情况，得单独拿出来处理。

    */
    if (pq->head->next == NULL)
    {
        free(pq->head);
        pq->head = pq->tail = NULL;
    }
    else
    {


        QNode* next = pq->head->next;     /*不能直接像69行那样写，这样的话就会造成“找不到要删的head节点，导致内存泄漏。一定要记得每删除一个“节点”时，记得free!”*/
        free(pq->head);
        pq->head = next;


    }

    pq->size--;
}


//	4.取队头元素
QDataType Queuefront(Queue* pq)
{
    assert(pq);
    assert(pq->head);
    return pq->head->val;
}

//5.取队尾元素
QDataType Queueback(Queue* pq)
{
    assert(pq);
    assert(pq->tail);
    return pq->tail->val;
}



//6. 获取队列中有效元素个数 
int QueueSize(Queue* pq)
{
    assert(pq);
    return pq->size;
}


//7. 检测队列是否为空，如果为空返回非零结果，如果非空返回0 
int QueueEmpty(Queue* pq)
{
    assert(pq);
    return pq->size == 0;
}


//8.销毁队列
void QueueDestroy(Queue* pq)
{

    assert(pq);
    QNode* cur = pq->head;
    while (cur)
    {
        QNode* next = cur->next;
        free(cur);
        cur = next;
    }



    pq->head = NULL;             //此时出了循环，head与tail节点都已经被释放，不用再ree
    pq->tail = NULL;
    pq->size = 0;
}



typedef struct {
    Queue q1;
    Queue q2;
    int top;
    int capacity;
} MyStack;


MyStack* myStackCreate() {
    MyStack* mystack = (MyStack*)malloc(sizeof(MyStack));
    if (mystack == NULL)
    {
        printf("malloc filed\n");
    }
    else
    {
        QueueInit(&(mystack->q1));
        QueueInit(&(mystack->q2));
        mystack->top = mystack->capacity = 0;

    }
    return mystack;
}

void myStackPush(MyStack* obj, int x) {
    Queue* push = &(obj->q1);
    if (obj->q2.size == 0)
    {
        push = &(obj->q2);
    }

    QueuePush(push, x);

}

int myStackPop(MyStack* obj) {
    // 确定源队列和目标队列
    Queue* src = &(obj->q1);
    Queue* dest = &(obj->q2);

    if (QueueEmpty(&obj->q1)) {
        src = &(obj->q2);
        dest = &(obj->q1);
    }

    // 将前 n-1 个元素转移到另一个队列
    while (QueueSize(src) > 1) {
        QueuePush(dest, Queuefront(src));
        QueuePop(src);
    }

    // 弹出最后一个元素（栈顶）
    int top = Queuefront(src);
    QueuePop(src);
    return top;
}


int myStackTop(MyStack* obj) {
    if (!QueueEmpty(&(obj->q1)))
    {
        return Queueback(&(obj->q1));
    }
    else
    {
        return Queueback(&(obj->q2));
    }

}



bool myStackEmpty(MyStack* obj) {
    if (obj->q1.size == 0 && obj->q2.size == 0)return true;
    else return false;
}






void myStackFree(MyStack* obj) {
    QueueDestroy(&(obj->q1));           //因为“队列”的底层实现是链表，所以在free释放“mystack”之前，需要先free释放q1 和 q2;
    QueueDestroy(&(obj->q2));

    free(obj);
    obj = NULL;

}

/**
 * Your MyStack struct will be instantiated and called as such:
 * MyStack* obj = myStackCreate();
 * myStackPush(obj, x);

 * int param_2 = myStackPop(obj);

 * int param_3 = myStackTop(obj);

 * bool param_4 = myStackEmpty(obj);

 * myStackFree(obj);
*/